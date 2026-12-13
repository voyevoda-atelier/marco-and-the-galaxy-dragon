// layerExImage API compatibility: Layer.light, Layer.colorize, Layer.noise,
// Layer.modulate.
//
// light, colorize and noise were written from the plugin's public script
// interface as games use it (for example Mahoyo's Kirikiroid2 patch.tjs links
// layereximage.dll and builds its noise and contrast effects on them).
// modulate is adapted from wamsoft's free source of the plugin, itself based
// on CxImage (see the comment above Modulate and
// layerExImage.CxImage-LICENSE.txt). Each method works in place on the
// layer's main image, inside the clip rectangle, and leaves the alpha channel
// untouched.
#include "LayerImpl.h"
#include "MsgIntf.h"
#include "ncbind.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>

#define NCB_MODULE_NAME TJS_W("layerExImage.dll")

namespace {
    // Scripts sometimes keep a reference to one of these methods and call it
    // without a layer as "this" (patch.tjs does so for noise). That must not
    // abort the script, so a missing layer is reported as "nothing to do".
    tTJSNI_Layer *FindLayer(iTJSDispatch2 *object) {
        tTJSNI_Layer *layer = nullptr;
        if(!object ||
           TJS_FAILED(object->NativeInstanceSupport(
               TJS_NIS_GETINSTANCE, tTJSNC_Layer::ClassID,
               reinterpret_cast<iTJSNativeInstance **>(&layer))) ||
           !layer || !layer->GetHasImage())
            return nullptr;
        return layer;
    }

    inline tjs_uint32 Clamp8(int value) {
        return static_cast<tjs_uint32>(std::clamp(value, 0, 255));
    }

    // Calls fn(r, g, b) for every pixel of the layer's clip rectangle and
    // writes the modified colour back. Additive-alpha layers store
    // premultiplied colour, so those are converted around the call.
    template <typename Fn> void ForEachPixel(tTJSNI_Layer *layer, Fn fn) {
        const tjs_int64 left = std::max<tjs_int64>(0, layer->GetClipLeft());
        const tjs_int64 top = std::max<tjs_int64>(0, layer->GetClipTop());
        const tjs_int64 right = std::min<tjs_int64>(
            layer->GetImageWidth(),
            static_cast<tjs_int64>(layer->GetClipLeft()) +
                layer->GetClipWidth());
        const tjs_int64 bottom = std::min<tjs_int64>(
            layer->GetImageHeight(),
            static_cast<tjs_int64>(layer->GetClipTop()) +
                layer->GetClipHeight());
        if(left >= right || top >= bottom)
            return;

        auto *pixels =
            static_cast<tjs_uint8 *>(layer->GetMainImagePixelBufferForWrite());
        if(!pixels)
            return;
        const auto pitch = layer->GetMainImagePixelBufferPitch();
        const bool additive = layer->GetType() == ltAddAlpha;

        for(auto y = top; y < bottom; ++y) {
            auto *row = reinterpret_cast<tjs_uint32 *>(
                pixels + static_cast<ptrdiff_t>(y) * pitch);
            for(auto x = left; x < right; ++x) {
                const tjs_uint32 pixel = row[x];
                const tjs_uint32 a = pixel >> 24;
                int r = (pixel >> 16) & 255;
                int g = (pixel >> 8) & 255;
                int b = pixel & 255;
                if(additive) {
                    if(a == 0)
                        continue; // fully transparent: nothing to tint
                    r = std::min(255, static_cast<int>(r * 255 / a));
                    g = std::min(255, static_cast<int>(g * 255 / a));
                    b = std::min(255, static_cast<int>(b * 255 / a));
                }
                fn(r, g, b);
                tjs_uint32 nr = Clamp8(r), ng = Clamp8(g), nb = Clamp8(b);
                if(additive) {
                    nr = nr * a / 255;
                    ng = ng * a / 255;
                    nb = nb * a / 255;
                }
                row[x] = (a << 24) | (nr << 16) | (ng << 8) | nb;
            }
        }
        layer->Update(
            tTVPRect(static_cast<tjs_int>(left) + layer->GetImageLeft(),
                     static_cast<tjs_int>(top) + layer->GetImageTop(),
                     static_cast<tjs_int>(right) + layer->GetImageLeft(),
                     static_cast<tjs_int>(bottom) + layer->GetImageTop()));
    }

    // light(brightness, contrast)
    //   brightness: -255..255, added to every colour channel
    //   contrast:   -127..127, scales the distance from mid grey
    tjs_error Light(tTJSVariant *, tjs_int count, tTJSVariant **args,
                    iTJSDispatch2 *object) {
        if(count < 1)
            return TJS_E_BADPARAMCOUNT;
        auto *layer = FindLayer(object);
        if(!layer)
            return TJS_S_OK;
        const double brightness =
            std::clamp(static_cast<double>(args[0]->AsReal()), -255.0, 255.0);
        const double contrast = count >= 2 && args[1]->Type() != tvtVoid
            ? std::clamp(static_cast<double>(args[1]->AsReal()), -127.0, 127.0)
            : 0.0;
        if(brightness == 0.0 && contrast == 0.0)
            return TJS_S_OK;
        const double gain = contrast >= 0.0 ? 128.0 / (128.0 - contrast)
                                            : (128.0 + contrast) / 128.0;
        tjs_uint8 table[256];
        for(int i = 0; i < 256; ++i) {
            const double v = (i + brightness - 127.5) * gain + 127.5;
            table[i] = static_cast<tjs_uint8>(
                std::clamp(static_cast<int>(std::lround(v)), 0, 255));
        }
        ForEachPixel(layer, [&table](int &r, int &g, int &b) {
            r = table[r];
            g = table[g];
            b = table[b];
        });
        return TJS_S_OK;
    }

    // noise(level): adds the same random offset in [-level, level] to the
    // three colour channels of each pixel (monochrome grain).
    tjs_error Noise(tTJSVariant *, tjs_int count, tTJSVariant **args,
                    iTJSDispatch2 *object) {
        if(count < 1)
            return TJS_E_BADPARAMCOUNT;
        auto *layer = FindLayer(object);
        if(!layer)
            return TJS_S_OK;
        const int level = std::clamp(
            static_cast<int>(std::lround(std::fabs(args[0]->AsReal()))), 0,
            255);
        if(level == 0)
            return TJS_S_OK;
        static std::uint32_t seed = 0x9E3779B9u;
        std::uint32_t state = seed;
        const std::uint32_t span = static_cast<std::uint32_t>(level) * 2 + 1;
        ForEachPixel(layer, [&state, span, level](int &r, int &g, int &b) {
            state ^= state << 13; // xorshift32
            state ^= state >> 17;
            state ^= state << 5;
            const int offset = static_cast<int>(state % span) - level;
            r += offset;
            g += offset;
            b += offset;
        });
        seed = state ? state : 0x9E3779B9u;
        return TJS_S_OK;
    }

    double HueToChannel(double p, double q, double t) {
        if(t < 0.0)
            t += 1.0;
        if(t > 1.0)
            t -= 1.0;
        if(t < 1.0 / 6.0)
            return p + (q - p) * 6.0 * t;
        if(t < 0.5)
            return q;
        if(t < 2.0 / 3.0)
            return p + (q - p) * (2.0 / 3.0 - t) * 6.0;
        return p;
    }

    // colorize(hue, saturation, blend)
    //   hue:        -180..180 degrees
    //   saturation: 0..100
    //   blend:      0..1, how much of the tinted colour replaces the original
    // Every pixel keeps its lightness and takes the given hue and saturation.
    tjs_error Colorize(tTJSVariant *, tjs_int count, tTJSVariant **args,
                       iTJSDispatch2 *object) {
        if(count < 2)
            return TJS_E_BADPARAMCOUNT;
        auto *layer = FindLayer(object);
        if(!layer)
            return TJS_S_OK;
        double hue = std::fmod(static_cast<double>(args[0]->AsReal()), 360.0);
        if(hue < 0.0)
            hue += 360.0;
        hue /= 360.0;
        const double saturation =
            std::clamp(static_cast<double>(args[1]->AsReal()), 0.0, 100.0) /
            100.0;
        const double blend = count >= 3 && args[2]->Type() != tvtVoid
            ? std::clamp(static_cast<double>(args[2]->AsReal()), 0.0, 1.0)
            : 1.0;
        if(blend == 0.0)
            return TJS_S_OK;
        ForEachPixel(layer, [hue, saturation, blend](int &r, int &g, int &b) {
            const double lightness =
                (0.299 * r + 0.587 * g + 0.114 * b) / 255.0;
            const double q = lightness < 0.5
                ? lightness * (1.0 + saturation)
                : lightness + saturation - lightness * saturation;
            const double p = 2.0 * lightness - q;
            const double tr = HueToChannel(p, q, hue + 1.0 / 3.0) * 255.0;
            const double tg = HueToChannel(p, q, hue) * 255.0;
            const double tb = HueToChannel(p, q, hue - 1.0 / 3.0) * 255.0;
            r = static_cast<int>(std::lround(r + (tr - r) * blend));
            g = static_cast<int>(std::lround(g + (tg - g) * blend));
            b = static_cast<int>(std::lround(b + (tb - b) * blend));
        });
        return TJS_S_OK;
    }

    // modulate(hue, saturation, luminance)
    //   hue:        -180..180 degrees, added to every pixel's hue
    //   saturation: -100..100 %, moves saturation towards 1 (positive) or 0
    //   luminance:  -100..100 %, moves lightness towards 1 (positive) or 0
    // Adapted from the free source of wamsoft's layerExImage plugin
    // (github.com/wamsoft/layerExImage, LayerExImage.cpp, commit 3aff625;
    // license: that of the Kirikiri core), so the arithmetic, including the
    // truncation back to 8 bits, matches the Windows plugin. That code takes
    // its HSL conversion from CxImage (Copyright (C) 2001 - 2011, Davide
    // Pizzolato, zlib-style license, notice in
    // layerExImage.CxImage-LICENSE.txt): ModulateHueToChannel is a modified
    // transposition of CxImage's HueToRGB, with the hue in 0..1 instead of
    // degrees.
    // Known differences from the Windows plugin:
    // - ltAddAlpha layers: ForEachPixel un-premultiplies the colour around
    //   the call and skips fully transparent pixels; the plugin works on the
    //   stored (premultiplied) values directly.
    // - saturation or luminance outside -100..100 can push a channel outside
    //   0..255: it is clamped here, while the plugin truncates it to a byte
    //   (the value wraps around).
    int ModulateHueToChannel(double n1, double n2, double hue) {
        if(hue < 0.0)
            hue += 1.0;
        else if(hue > 1.0)
            hue -= 1.0;
        double color;
        if(hue < 1.0 / 6.0)
            color = n1 + (n2 - n1) * hue * 6.0;
        else if(hue < 1.0 / 2.0)
            color = n2;
        else if(hue < 2.0 / 3.0)
            color = n1 + (n2 - n1) * (2.0 / 3.0 - hue) * 6.0;
        else
            color = n1;
        return static_cast<int>(color * 255.0);
    }

    void ModulatePixel(int &r, int &g, int &b, double h, double s, double l) {
        const double red = r / 255.0, green = g / 255.0, blue = b / 255.0;
        const double cMax = std::max(std::max(red, green), blue);
        const double cMin = std::min(std::min(red, green), blue);
        const double delta = cMax - cMin;
        const double add = cMax + cMin;
        double luminance = add / 2.0;
        double hue = 0.0, saturation = 0.0;
        if(delta != 0.0) {
            saturation = luminance < 0.5 ? delta / add : delta / (2.0 - add);
            if(red == cMax)
                hue = (green - blue) / delta;
            else if(green == cMax)
                hue = 2.0 + (blue - red) / delta;
            else
                hue = 4.0 + (red - green) / delta;
            hue /= 6.0;
        }
        hue += h;
        while(hue < 0.0)
            hue += 1.0;
        while(hue > 1.0)
            hue -= 1.0;
        saturation += s > 0.0 ? (1.0 - saturation) * s : saturation * s;
        luminance += l > 0.0 ? (1.0 - luminance) * l : luminance * l;
        if(saturation == 0.0) {
            r = g = b = static_cast<int>(luminance * 255.0);
            return;
        }
        const double m2 = luminance <= 0.5
            ? luminance * (1.0 + saturation)
            : luminance + saturation - luminance * saturation;
        const double m1 = 2.0 * luminance - m2;
        r = ModulateHueToChannel(m1, m2, hue + 1.0 / 3.0);
        g = ModulateHueToChannel(m1, m2, hue);
        b = ModulateHueToChannel(m1, m2, hue - 1.0 / 3.0);
    }

    tjs_error Modulate(tTJSVariant *, tjs_int count, tTJSVariant **args,
                       iTJSDispatch2 *object) {
        if(count < 3)
            return TJS_E_BADPARAMCOUNT;
        auto *layer = FindLayer(object);
        if(!layer)
            return TJS_S_OK;
        // The Windows plugin takes ints (ncbind converts the arguments).
        const double h = static_cast<int>(args[0]->AsInteger()) / 360.0;
        const double s = static_cast<int>(args[1]->AsInteger()) / 100.0;
        const double l = static_cast<int>(args[2]->AsInteger()) / 100.0;
        ForEachPixel(layer, [h, s, l](int &r, int &g, int &b) {
            ModulatePixel(r, g, b, h, s, l);
        });
        return TJS_S_OK;
    }
} // namespace

NCB_ATTACH_FUNCTION(light, Layer, Light);
NCB_ATTACH_FUNCTION(noise, Layer, Noise);
NCB_ATTACH_FUNCTION(colorize, Layer, Colorize);
NCB_ATTACH_FUNCTION(modulate, Layer, Modulate);
