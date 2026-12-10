// layerExBTOA API compatibility; see docs/reference/plugins.md for provenance.
#include "LayerImpl.h"
#include "MsgIntf.h"
#include "ncbind.hpp"

#include <algorithm>
#include <cstddef>
#include <vector>

#define NCB_MODULE_NAME TJS_W("layerExBTOA.dll")

namespace {
    tTJSNI_Layer *RequireLayer(iTJSDispatch2 *object) {
        tTJSNI_Layer *layer = nullptr;
        if(!object ||
           TJS_FAILED(object->NativeInstanceSupport(
               TJS_NIS_GETINSTANCE, tTJSNC_Layer::ClassID,
               reinterpret_cast<iTJSNativeInstance **>(&layer))) ||
           !layer || !layer->GetHasImage())
            TVPThrowExceptionMessage(
                TJS_W("layerExBTOA requires a Layer with an image"));
        return layer;
    }

    tjs_uint32 MultiplyAlpha(tjs_uint32 value, tjs_uint32 alpha) {
        const auto product = value * alpha;
        return (product + (product >> 7)) >> 8;
    }

    tjs_error ClipAlphaRect(tTJSVariant *, tjs_int count, tTJSVariant **args,
                            iTJSDispatch2 *object) {
        if(count < 7)
            return TJS_E_BADPARAMCOUNT;
        // Public coordinates are signed 32-bit; intermediates must not overflow
        // when a rectangle is far outside either image.
        const tjs_int64 dx = static_cast<tjs_int32>(args[0]->AsInteger());
        const tjs_int64 dy = static_cast<tjs_int32>(args[1]->AsInteger());
        const tjs_int64 sx = static_cast<tjs_int32>(args[3]->AsInteger());
        const tjs_int64 sy = static_cast<tjs_int32>(args[4]->AsInteger());
        const tjs_int64 width = static_cast<tjs_int32>(args[5]->AsInteger());
        const tjs_int64 height = static_cast<tjs_int32>(args[6]->AsInteger());
        if(width <= 0 || height <= 0)
            return TJS_E_INVALIDPARAM;
        const auto clear = count >= 8 && args[7]->Type() != tvtVoid
            ? args[7]->AsInteger()
            : -1;
        const bool hasClear = clear >= 0 && clear <= 255;
        auto *dest = RequireLayer(object);
        auto *src = RequireLayer(args[2]->AsObjectNoAddRef());

        const tjs_int64 left = std::max<tjs_int64>(0, dest->GetClipLeft());
        const tjs_int64 top = std::max<tjs_int64>(0, dest->GetClipTop());
        const tjs_int64 right = std::min<tjs_int64>(
            dest->GetImageWidth(),
            static_cast<tjs_int64>(dest->GetClipLeft()) + dest->GetClipWidth());
        const tjs_int64 bottom = std::min<tjs_int64>(
            dest->GetImageHeight(),
            static_cast<tjs_int64>(dest->GetClipTop()) + dest->GetClipHeight());
        if(left >= right || top >= bottom)
            return TJS_S_OK;

        const auto x0 = std::max({ left, dx, dx - sx });
        const auto y0 = std::max({ top, dy, dy - sy });
        const auto x1 = std::min(
            { right, dx + width,
              dx + static_cast<tjs_int64>(src->GetImageWidth()) - sx });
        const auto y1 = std::min(
            { bottom, dy + height,
              dy + static_cast<tjs_int64>(src->GetImageHeight()) - sy });
        const bool overlaps = x0 < x1 && y0 < y1;
        if(!overlaps && !hasClear)
            return TJS_S_OK;

        // Snapshot the mask before requesting writable storage. This handles
        // overlapping self-copies and assignImages copy-on-write on both GPU
        // and software textures, without retaining an invalidated read pointer.
        std::vector<tjs_uint8> mask;
        if(overlaps) {
            mask.resize(static_cast<size_t>(x1 - x0) * (y1 - y0));
            const auto *pixels =
                static_cast<const tjs_uint8 *>(src->GetMainImagePixelBuffer());
            if(!pixels)
                TVPThrowExceptionMessage(
                    TJS_W("clipAlphaRect cannot read source image"));
            const auto pitch = src->GetMainImagePixelBufferPitch();
            size_t index = 0;
            for(auto y = y0; y < y1; ++y) {
                const auto *row = reinterpret_cast<const tjs_uint32 *>(
                    pixels + static_cast<ptrdiff_t>(sy + y - dy) * pitch);
                for(auto x = x0; x < x1; ++x)
                    mask[index++] = row[sx + x - dx] >> 24;
            }
        }

        auto *pixels =
            static_cast<tjs_uint8 *>(dest->GetMainImagePixelBufferForWrite());
        if(!pixels)
            TVPThrowExceptionMessage(
                TJS_W("clipAlphaRect cannot write destination image"));
        const auto pitch = dest->GetMainImagePixelBufferPitch();
        const bool additive = dest->GetType() == ltAddAlpha;
        const auto drawLeft = hasClear ? left : x0;
        const auto drawTop = hasClear ? top : y0;
        const auto drawRight = hasClear ? right : x1;
        const auto drawBottom = hasClear ? bottom : y1;
        for(auto y = drawTop; y < drawBottom; ++y) {
            auto *row = reinterpret_cast<tjs_uint32 *>(
                pixels + static_cast<ptrdiff_t>(y) * pitch);
            for(auto x = drawLeft; x < drawRight; ++x) {
                const bool inside =
                    overlaps && x >= x0 && x < x1 && y >= y0 && y < y1;
                const tjs_uint32 alpha = inside
                    ? mask[static_cast<size_t>(y - y0) * (x1 - x0) + x - x0]
                    : static_cast<tjs_uint32>(clear);
                const auto pixel = row[x];
                if(additive) {
                    // Premultiplied color must follow alpha, including clear.
                    tjs_uint32 value = 0;
                    for(int shift = 0; shift < 32; shift += 8)
                        value |= MultiplyAlpha((pixel >> shift) & 255, alpha)
                            << shift;
                    row[x] = value;
                } else {
                    const auto value =
                        inside ? MultiplyAlpha(pixel >> 24, alpha) : alpha;
                    row[x] = (pixel & 0xffffff) | (value << 24);
                }
            }
        }
        dest->Update(
            tTVPRect(static_cast<tjs_int>(drawLeft) + dest->GetImageLeft(),
                     static_cast<tjs_int>(drawTop) + dest->GetImageTop(),
                     static_cast<tjs_int>(drawRight) + dest->GetImageLeft(),
                     static_cast<tjs_int>(drawBottom) + dest->GetImageTop()));
        return TJS_S_OK;
    }

    // The functions below follow wamsoft/layerExBTOA Main.cpp (copyRightBlue
    // ToLeftAlpha, copyBottomBlueToTopAlpha, fillAlpha, copyAlphaToProvince),
    // rewritten on the native Layer API. The clip rectangle is intersected
    // with the image, which the original assumes.
    struct ClipArea {
        tjs_int left, top, right, bottom;
        bool Empty() const { return left >= right || top >= bottom; }
    };

    ClipArea ImageClip(tTJSNI_Layer *layer) {
        ClipArea area;
        area.left = std::max<tjs_int>(0, layer->GetClipLeft());
        area.top = std::max<tjs_int>(0, layer->GetClipTop());
        area.right = std::min<tjs_int>(
            layer->GetImageWidth(), layer->GetClipLeft() + layer->GetClipWidth());
        area.bottom = std::min<tjs_int>(layer->GetImageHeight(),
                                        layer->GetClipTop() +
                                            layer->GetClipHeight());
        return area;
    }

    void UpdateArea(tTJSNI_Layer *layer, tjs_int left, tjs_int top,
                    tjs_int right, tjs_int bottom) {
        layer->Update(tTVPRect(left + layer->GetImageLeft(),
                               top + layer->GetImageTop(),
                               right + layer->GetImageLeft(),
                               bottom + layer->GetImageTop()));
    }

    tjs_uint8 *WritablePixels(tTJSNI_Layer *layer) {
        auto *pixels =
            static_cast<tjs_uint8 *>(layer->GetMainImagePixelBufferForWrite());
        if(!pixels)
            TVPThrowExceptionMessage(TJS_W("Layer image is not writable"));
        return pixels;
    }

    // Layer.fillAlpha(): set alpha to 255 inside the clip rectangle.
    tjs_error FillAlpha(tTJSVariant *, tjs_int, tTJSVariant **,
                        iTJSDispatch2 *object) {
        auto *layer = RequireLayer(object);
        const auto area = ImageClip(layer);
        if(area.Empty())
            return TJS_S_OK;
        auto *pixels = WritablePixels(layer);
        const auto pitch = layer->GetMainImagePixelBufferPitch();
        for(auto y = area.top; y < area.bottom; ++y) {
            auto *row = reinterpret_cast<tjs_uint32 *>(
                pixels + static_cast<ptrdiff_t>(y) * pitch);
            for(auto x = area.left; x < area.right; ++x)
                row[x] |= 0xff000000u;
        }
        UpdateArea(layer, area.left, area.top, area.right, area.bottom);
        return TJS_S_OK;
    }

    // Copy the blue channel of the right (or bottom) half of the image into
    // the alpha channel of the left (or top) half.
    tjs_error CopyBlueToAlpha(iTJSDispatch2 *object, bool horizontal) {
        auto *layer = RequireLayer(object);
        tjs_int width = layer->GetImageWidth();
        tjs_int height = layer->GetImageHeight();
        if(horizontal)
            width /= 2;
        else
            height /= 2;
        auto *pixels = WritablePixels(layer);
        const auto pitch = layer->GetMainImagePixelBufferPitch();
        for(tjs_int y = 0; y < height; ++y) {
            auto *row = reinterpret_cast<tjs_uint32 *>(
                pixels + static_cast<ptrdiff_t>(y) * pitch);
            const auto *src = horizontal
                ? row + width
                : reinterpret_cast<const tjs_uint32 *>(
                      pixels + static_cast<ptrdiff_t>(y + height) * pitch);
            for(tjs_int x = 0; x < width; ++x)
                row[x] = (row[x] & 0xffffff) | ((src[x] & 0xff) << 24);
        }
        UpdateArea(layer, 0, 0, width, height);
        return TJS_S_OK;
    }

    tjs_error CopyRightBlueToLeftAlpha(tTJSVariant *, tjs_int, tTJSVariant **,
                                       iTJSDispatch2 *object) {
        return CopyBlueToAlpha(object, true);
    }

    tjs_error CopyBottomBlueToTopAlpha(tTJSVariant *, tjs_int, tTJSVariant **,
                                       iTJSDispatch2 *object) {
        return CopyBlueToAlpha(object, false);
    }

    // Layer.copyAlphaToProvince(threshold = -1, matched = 1, otherwise = 0)
    tjs_error CopyAlphaToProvince(tTJSVariant *, tjs_int count,
                                  tTJSVariant **args, iTJSDispatch2 *object) {
        const auto param = [count, args](int i, tjs_int64 fallback) {
            return count > i && args[i]->Type() != tvtVoid
                ? args[i]->AsInteger()
                : fallback;
        };
        const auto threshold = param(0, -1);
        const auto matched = param(1, 1);
        const auto otherwise = param(2, 0);
        const auto valid = [](tjs_int64 v) { return v >= 0 && v < 256; };
        int mode = 0; // copy alpha as is
        if(valid(threshold)) {
            if(!valid(matched) && !valid(otherwise))
                return TJS_S_OK;
            mode = valid(matched) && valid(otherwise) ? 1
                : valid(matched)                       ? 3
                                                       : 4;
        } else if(threshold >= 256) {
            if(!valid(otherwise))
                return TJS_S_OK;
            mode = 2;
        }
        auto *layer = RequireLayer(object);
        const auto area = ImageClip(layer);
        if(area.Empty())
            return TJS_S_OK;
        const auto *src = static_cast<const tjs_uint8 *>(
            layer->GetMainImagePixelBuffer());
        auto *dst = static_cast<tjs_uint8 *>(
            layer->GetProvinceImagePixelBufferForWrite());
        if(!src || !dst)
            TVPThrowExceptionMessage(
                TJS_W("copyAlphaToProvince needs image and province buffers"));
        const auto spitch = layer->GetMainImagePixelBufferPitch();
        const auto dpitch = layer->GetProvinceImagePixelBufferPitch();
        const auto th = static_cast<tjs_uint32>(threshold);
        const auto on = static_cast<tjs_uint8>(matched);
        const auto off = static_cast<tjs_uint8>(otherwise);
        for(auto y = area.top; y < area.bottom; ++y) {
            const auto *srow = reinterpret_cast<const tjs_uint32 *>(
                src + static_cast<ptrdiff_t>(y) * spitch);
            auto *drow = dst + static_cast<ptrdiff_t>(y) * dpitch;
            for(auto x = area.left; x < area.right; ++x) {
                const tjs_uint32 a = srow[x] >> 24;
                switch(mode) {
                    case 0: drow[x] = static_cast<tjs_uint8>(a); break;
                    case 1: drow[x] = a >= th ? on : off; break;
                    case 2: drow[x] = off; break;
                    case 3: if(a >= th) drow[x] = on; break;
                    case 4: if(a < th) drow[x] = off; break;
                }
            }
        }
        UpdateArea(layer, area.left, area.top, area.right, area.bottom);
        return TJS_S_OK;
    }
} // namespace

NCB_ATTACH_FUNCTION(clipAlphaRect, Layer, ClipAlphaRect);
NCB_ATTACH_FUNCTION(fillAlpha, Layer, FillAlpha);
NCB_ATTACH_FUNCTION(copyRightBlueToLeftAlpha, Layer, CopyRightBlueToLeftAlpha);
NCB_ATTACH_FUNCTION(copyBottomBlueToTopAlpha, Layer, CopyBottomBlueToTopAlpha);
NCB_ATTACH_FUNCTION(copyAlphaToProvince, Layer, CopyAlphaToProvince);
