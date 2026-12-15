// tjsDataPack compatibility: Scripts.loadDataPack(storage, options = void).
//
// Kirikiri Z games built on wamsoft's KAGEX ship this module inside
// PackinOne.dll. Its file format ("TJS/4s0") is not published; it was
// recovered by disassembling the original module, see
// docs/reference/plugins.md ("tjsDataPack"). Only loading is implemented:
// Marco & The Galaxy Dragon checks that saveDataPack exists before saving
// with it, and saves its usual .ksd files without it.
//
// Layout: 16-byte header ("TJS/", compression char, "s0\0", salt, cipher
// kind, IV length), optional IV bytes, then the body. The body is XORed with
// a ChaCha-based key stream (key = keyed BLAKE2s of the IV, nonce = XXH32),
// split in LZ4 blocks, and holds one serialized TJS value whose type bytes
// are each followed by a check byte.
#include "tjsCommHead.h"
#include "ncbind.hpp"
#include "StorageIntf.h"
#include "MsgIntf.h"
#include "tjsArray.h"
#include "tjsDictionary.h"

#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

#define NCB_MODULE_NAME TJS_W("tjsDataPack.dll")

namespace {

    using u8 = std::uint8_t;
    using u32 = std::uint32_t;
    using u64 = std::uint64_t;

    [[noreturn]] void Fail(const tjs_char *what) {
        TVPThrowExceptionMessage(
            (ttstr(TJS_W("loadDataPack: ")) + what).c_str());
    }

    u32 Rotl(u32 x, int r) { return (x << r) | (x >> (32 - r)); }
    u32 Rotr(u32 x, int r) { return (x >> r) | (x << (32 - r)); }
    u32 Le32(const u8 *p) {
        return p[0] | (u32(p[1]) << 8) | (u32(p[2]) << 16) | (u32(p[3]) << 24);
    }

    u32 Xxh32(const u8 *p, size_t len, u32 seed) {
        constexpr u32 P1 = 2654435761u, P2 = 2246822519u, P3 = 3266489917u,
                      P4 = 668265263u, P5 = 374761393u;
        const u8 *end = p + len;
        u32 h;
        if(len >= 16) {
            u32 v[4] = { seed + P1 + P2, seed + P2, seed, seed - P1 };
            while(end - p >= 16) {
                for(u32 &lane : v) {
                    lane = Rotl(lane + Le32(p) * P2, 13) * P1;
                    p += 4;
                }
            }
            h = Rotl(v[0], 1) + Rotl(v[1], 7) + Rotl(v[2], 12) +
                Rotl(v[3], 18);
        } else {
            h = seed + P5;
        }
        h += static_cast<u32>(len);
        while(end - p >= 4) {
            h = Rotl(h + Le32(p) * P3, 17) * P4;
            p += 4;
        }
        while(p < end)
            h = Rotl(h + *p++ * P5, 11) * P1;
        h ^= h >> 15;
        h *= P2;
        h ^= h >> 13;
        h *= P3;
        h ^= h >> 16;
        return h;
    }

    // BLAKE2s (RFC 7693) with a key, 32-byte digest.
    void Blake2s(const u8 *key, size_t keylen, const u8 *msg, size_t msglen,
                 u8 out[32]) {
        static const u32 IV[8] = { 0x6A09E667, 0xBB67AE85, 0x3C6EF372,
                                   0xA54FF53A, 0x510E527F, 0x9B05688C,
                                   0x1F83D9AB, 0x5BE0CD19 };
        static const u8 SIGMA[10][16] = {
            { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15 },
            { 14, 10, 4, 8, 9, 15, 13, 6, 1, 12, 0, 2, 11, 7, 5, 3 },
            { 11, 8, 12, 0, 5, 2, 15, 13, 10, 14, 3, 6, 7, 1, 9, 4 },
            { 7, 9, 3, 1, 13, 12, 11, 14, 2, 6, 5, 10, 4, 0, 15, 8 },
            { 9, 0, 5, 7, 2, 4, 10, 15, 14, 1, 11, 12, 6, 8, 3, 13 },
            { 2, 12, 6, 10, 0, 11, 8, 3, 4, 13, 7, 5, 15, 14, 1, 9 },
            { 12, 5, 1, 15, 14, 13, 4, 10, 0, 7, 6, 3, 9, 2, 8, 11 },
            { 13, 11, 7, 14, 12, 1, 3, 9, 5, 0, 15, 4, 8, 6, 2, 10 },
            { 6, 15, 14, 9, 11, 3, 0, 8, 12, 2, 13, 7, 1, 4, 10, 5 },
            { 10, 2, 8, 4, 7, 6, 1, 5, 15, 11, 9, 14, 3, 12, 13, 0 },
        };
        u32 h[8];
        std::memcpy(h, IV, sizeof(h));
        h[0] ^= 0x01010000u ^ (u32(keylen) << 8) ^ 32u;
        std::vector<u8> data;
        if(keylen) {
            data.assign(64, 0);
            std::memcpy(data.data(), key, keylen);
        }
        data.insert(data.end(), msg, msg + msglen);
        u64 counter = 0;
        size_t off = 0;
        do {
            u8 block[64] = {};
            const size_t n = std::min<size_t>(64, data.size() - off);
            if(n)
                std::memcpy(block, data.data() + off, n);
            off += n;
            counter += n;
            const bool last = off >= data.size();
            u32 m[16], v[16];
            for(int i = 0; i < 16; ++i)
                m[i] = Le32(block + 4 * i);
            for(int i = 0; i < 8; ++i) {
                v[i] = h[i];
                v[i + 8] = IV[i];
            }
            v[12] ^= static_cast<u32>(counter);
            v[13] ^= static_cast<u32>(counter >> 32);
            if(last)
                v[14] = ~v[14];
            auto g = [&v, &m](int a, int b, int c, int d, int x, int y) {
                v[a] += v[b] + m[x];
                v[d] = Rotr(v[d] ^ v[a], 16);
                v[c] += v[d];
                v[b] = Rotr(v[b] ^ v[c], 12);
                v[a] += v[b] + m[y];
                v[d] = Rotr(v[d] ^ v[a], 8);
                v[c] += v[d];
                v[b] = Rotr(v[b] ^ v[c], 7);
            };
            for(const auto &s : SIGMA) {
                g(0, 4, 8, 12, s[0], s[1]);
                g(1, 5, 9, 13, s[2], s[3]);
                g(2, 6, 10, 14, s[4], s[5]);
                g(3, 7, 11, 15, s[6], s[7]);
                g(0, 5, 10, 15, s[8], s[9]);
                g(1, 6, 11, 12, s[10], s[11]);
                g(2, 7, 8, 13, s[12], s[13]);
                g(3, 4, 9, 14, s[14], s[15]);
            }
            for(int i = 0; i < 8; ++i)
                h[i] ^= v[i] ^ v[i + 8];
            if(last)
                break;
        } while(true);
        for(int i = 0; i < 8; ++i)
            for(int j = 0; j < 4; ++j)
                out[4 * i + j] = static_cast<u8>(h[i] >> (8 * j));
    }

    void ChaChaBlock(const u32 in[16], int rounds, u32 out[16]) {
        u32 x[16];
        std::memcpy(x, in, sizeof(x));
        auto qr = [&x](int a, int b, int c, int d) {
            x[a] += x[b];
            x[d] = Rotl(x[d] ^ x[a], 16);
            x[c] += x[d];
            x[b] = Rotl(x[b] ^ x[c], 12);
            x[a] += x[b];
            x[d] = Rotl(x[d] ^ x[a], 8);
            x[c] += x[d];
            x[b] = Rotl(x[b] ^ x[c], 7);
        };
        for(int i = 0; i < (rounds - 1) / 2 + 1; ++i) {
            qr(0, 4, 8, 12);
            qr(1, 5, 9, 13);
            qr(2, 6, 10, 14);
            qr(3, 7, 11, 15);
            qr(0, 5, 10, 15);
            qr(1, 6, 11, 12);
            qr(2, 7, 8, 13);
            qr(3, 4, 9, 14);
        }
        for(int i = 0; i < 16; ++i)
            out[i] = x[i] + in[i];
    }

    // XOR data with the module's key stream: one ChaCha block per refill,
    // followed by a xorshift32 expansion of the previous words.
    void Decrypt(std::vector<u8> &data, u32 salt, int kind,
                 const std::string &iv) {
        int rounds, blocks;
        switch(kind) {
            case 1: rounds = 8; blocks = 16; break;
            case 2: rounds = 12; blocks = 8; break;
            case 3: rounds = 20; blocks = 4; break;
            case 4: rounds = 8; blocks = 1; break;
            case 5: rounds = 12; blocks = 1; break;
            case 6: rounds = 20; blocks = 1; break;
            default: Fail(TJS_W("unknown cipher"));
        }
        const u8 saltBytes[4] = { u8(salt), u8(salt >> 8), u8(salt >> 16),
                                  u8(salt >> 24) };
        u8 key[32];
        Blake2s(saltBytes, 4,
                reinterpret_cast<const u8 *>(iv.data()), iv.size(), key);
        const u32 nonce =
            Xxh32(reinterpret_cast<const u8 *>(iv.data()), iv.size(), salt);
        u32 alt = 0xFFFFFFFFu;
        if(blocks > 1) {
            if(salt ^ nonce)
                alt = salt ^ nonce;
            else if(salt)
                alt = salt;
        }
        u32 state[16] = { 0x61707865, 0x3320646E, 0x79622D32, 0x6B206574 };
        for(int i = 0; i < 8; ++i)
            state[4 + i] = Le32(key + 4 * i);
        state[14] = nonce;
        state[15] = salt;
        std::vector<u32> words(static_cast<size_t>(blocks) * 16);
        u64 counter = 0;
        for(size_t pos = 0; pos < data.size();) {
            state[12] = static_cast<u32>(counter);
            state[13] = static_cast<u32>(counter >> 32);
            ++counter;
            ChaChaBlock(state, rounds, words.data());
            for(size_t i = 16; i < words.size(); ++i) {
                u32 w = words[i - 16];
                w ^= w << 13;
                w ^= w >> 17;
                w ^= w << 5;
                words[i] = w ? w : alt;
            }
            for(size_t i = 0; i < words.size() * 4 && pos < data.size();
                ++i, ++pos)
                data[pos] ^= static_cast<u8>(words[i / 4] >> (8 * (i % 4)));
        }
    }

    // LZ4 blocks prefixed by their 16-bit size; history is shared between
    // blocks (LZ4_decompress_safe_continue on the writer side).
    // Upper bound on the unpacked size: LZ4 cannot expand more than 255:1,
    // and no data pack comes close to this; it stops a crafted file from
    // exhausting memory.
    constexpr size_t kMaxUnpacked = size_t(256) << 20;

    std::vector<u8> Unpack(const std::vector<u8> &in) {
        std::vector<u8> out;
        size_t p = 0;
        while(p + 2 <= in.size()) {
            const size_t n = in[p] | (in[p + 1] << 8);
            p += 2;
            if(n == 0)
                break;
            if(n > in.size() - p)
                Fail(TJS_W("truncated block"));
            const size_t end = p + n;
            while(p < end) {
                const u8 token = in[p++];
                size_t lit = token >> 4;
                if(lit == 15) {
                    u8 c;
                    do {
                        if(p >= end)
                            Fail(TJS_W("bad LZ4 data"));
                        c = in[p++];
                        lit += c;
                    } while(c == 255);
                }
                if(lit > end - p)
                    Fail(TJS_W("bad LZ4 data"));
                if(lit > kMaxUnpacked - out.size())
                    Fail(TJS_W("data pack too large"));
                out.insert(out.end(), in.begin() + p, in.begin() + p + lit);
                p += lit;
                if(p >= end)
                    break;
                if(end - p < 2)
                    Fail(TJS_W("bad LZ4 data"));
                const size_t offset = in[p] | (in[p + 1] << 8);
                p += 2;
                size_t match = token & 15;
                if(match == 15) {
                    u8 c;
                    do {
                        if(p >= end)
                            Fail(TJS_W("bad LZ4 data"));
                        c = in[p++];
                        match += c;
                    } while(c == 255);
                }
                match += 4;
                if(offset == 0 || offset > out.size())
                    Fail(TJS_W("bad LZ4 offset"));
                if(match > kMaxUnpacked - out.size())
                    Fail(TJS_W("data pack too large"));
                const size_t from = out.size() - offset;
                for(size_t i = 0; i < match; ++i)
                    out.push_back(out[from + i]);
            }
        }
        return out;
    }

    class Reader {
    public:
        Reader(const std::vector<u8> &data, u32 salt) : d_(data) {
            s_[0] = static_cast<u8>((salt >> 24) ^ salt);
            s_[1] = static_cast<u8>(salt >> 8);
            s_[2] = static_cast<u8>(salt >> 16);
        }

        tTJSVariant Value() {
            // Nesting limit, so that a crafted file cannot exhaust the stack.
            struct Depth {
                int &d;
                explicit Depth(int &d) : d(d) {
                    if(++d > 256)
                        Fail(TJS_W("data pack nested too deeply"));
                }
                ~Depth() { --d; }
            } depth(depth_);
            const u8 type = Byte();
            const u8 check = Byte();
            if(check != (type == 0 ? s_[2] : Step()))
                Fail(TJS_W("check byte mismatch"));
            switch(type) {
                case 0x00:
                    return tTJSVariant();
                case 0x01:
                    return tTJSVariant(static_cast<iTJSDispatch2 *>(nullptr));
                case 0x02:
                    return tTJSVariant(Text());
                case 0x03: {
                    const u32 n = U32();
                    const u8 *p = Take(n);
                    return tTJSVariant(p, n);
                }
                case 0x04: {
                    const u8 *p = Take(8);
                    const u64 v = u64(Le32(p)) | (u64(Le32(p + 4)) << 32);
                    return tTJSVariant(static_cast<tjs_int64>(v));
                }
                case 0x05: {
                    const u8 *p = Take(8);
                    const u64 bits = u64(Le32(p)) | (u64(Le32(p + 4)) << 32);
                    double v;
                    std::memcpy(&v, &bits, sizeof(v));
                    return tTJSVariant(static_cast<tjs_real>(v));
                }
                case 0x81: {
                    const u32 n = U32();
                    iTJSDispatch2 *array = TJSCreateArrayObject();
                    tTJSVariant result(array, array);
                    array->Release();
                    for(u32 i = 0; i < n; ++i) {
                        tTJSVariant item = Value();
                        array->PropSetByNum(TJS_MEMBERENSURE, i, &item, array);
                    }
                    return result;
                }
                case 0xC1: {
                    const u32 n = U32();
                    iTJSDispatch2 *dict = TJSCreateDictionaryObject();
                    tTJSVariant result(dict, dict);
                    dict->Release();
                    for(u32 i = 0; i < n; ++i) {
                        const ttstr key = Text();
                        tTJSVariant item = Value();
                        dict->PropSet(TJS_MEMBERENSURE, key.c_str(), nullptr,
                                      &item, dict);
                    }
                    return result;
                }
                default:
                    Fail(TJS_W("unknown value type"));
            }
        }

        bool TrailerOk() {
            Step();
            Step();
            Step();
            const u32 expected =
                (u32(s_[0]) << 16) | (u32(s_[1]) << 8) | s_[2];
            return U32() == expected && pos_ == d_.size();
        }

    private:
        u8 Step() {
            const u8 t = static_cast<u8>(s_[0] ^ (s_[0] << 1));
            const u8 n = static_cast<u8>(
                (static_cast<u8>((t >> 2) ^ s_[2]) >> 3) ^ s_[2] ^ t);
            s_[0] = s_[1];
            s_[1] = s_[2];
            s_[2] = n;
            return n;
        }
        const u8 *Take(size_t n) {
            if(n > d_.size() - pos_)
                Fail(TJS_W("truncated data"));
            const u8 *p = d_.data() + pos_;
            pos_ += n;
            return p;
        }
        u8 Byte() { return *Take(1); }
        u32 U32() { return Le32(Take(4)); }
        ttstr Text() {
            const u32 n = U32();
            if(n > (d_.size() - pos_) / 2)
                Fail(TJS_W("truncated string"));
            const u8 *p = Take(static_cast<size_t>(n) * 2);
            std::u16string s(n, u'\0');
            for(u32 i = 0; i < n; ++i)
                s[i] = static_cast<char16_t>(p[2 * i] | (p[2 * i + 1] << 8));
            return ttstr(s.c_str());
        }

        const std::vector<u8> &d_;
        size_t pos_ = 0;
        int depth_ = 0;
        u8 s_[3];
    };

    tTJSVariant LoadDataPack(const ttstr &storage, const std::string &outerIV) {
        std::unique_ptr<tTJSBinaryStream> stream(TVPCreateStream(storage));
        if(!stream)
            Fail(TJS_W("cannot open storage"));
        const u64 size = stream->GetSize();
        if(size < 16 || size > 0x7FFFFFFF)
            Fail(TJS_W("bad size"));
        std::vector<u8> raw(static_cast<size_t>(size));
        stream->ReadBuffer(raw.data(), static_cast<tjs_uint>(size));
        if(std::memcmp(raw.data(), "TJS/", 4) != 0)
            Fail(TJS_W("not a little-endian data pack"));
        if(raw[5] != 's' || raw[6] != '0' || raw[7] != 0)
            Fail(TJS_W("unknown version"));
        const char compression = static_cast<char>(raw[4]);
        const u32 salt = Le32(&raw[8]);
        const int kind = raw[12] | (raw[13] << 8);
        const size_t ivLength = raw[14] | (raw[15] << 8);
        if(ivLength > raw.size() - 16)
            Fail(TJS_W("bad header"));
        std::string iv(reinterpret_cast<const char *>(&raw[16]), ivLength);
        if(!outerIV.empty())
            iv = outerIV;
        std::vector<u8> body(raw.begin() + 16 + ivLength, raw.end());
        if(kind)
            Decrypt(body, salt, kind, iv);
        std::vector<u8> data;
        if(compression == '4')
            data = Unpack(body);
        else if(compression == 'n') // PackinOne.dll table "n4": n = stored
            data.swap(body);
        else
            Fail(TJS_W("unknown compression"));
        Reader reader(data, salt);
        tTJSVariant value = reader.Value();
        if(!reader.TrailerOk())
            Fail(TJS_W("check value mismatch"));
        return value;
    }

    tjs_error LoadDataPackMethod(tTJSVariant *result,
                                                 tjs_int count,
                                                 tTJSVariant **args,
                                                 iTJSDispatch2 *) {
        if(count < 1)
            return TJS_E_BADPARAMCOUNT;
        std::string outerIV;
        if(count >= 2 && args[1]->Type() == tvtObject) {
            if(iTJSDispatch2 *options = args[1]->AsObjectNoAddRef()) {
                tTJSVariant v;
                if(TJS_SUCCEEDED(options->PropGet(0, TJS_W("outeriv"), nullptr,
                                                  &v, options)) &&
                   v.Type() != tvtVoid)
                    outerIV = ttstr(v).AsStdString();
            }
        }
        tTJSVariant value = LoadDataPack(*args[0], outerIV);
        if(result)
            *result = value;
        return TJS_S_OK;
    }

} // namespace

NCB_ATTACH_FUNCTION(loadDataPack, Scripts, LoadDataPackMethod);
