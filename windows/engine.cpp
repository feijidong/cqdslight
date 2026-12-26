#include "engine.h"
#include <fstream>
#include <span>
#include <png.h>
#include <lcms2.h>
#include <turbojpeg.h>
#include <webp/decode.h>
#include <libheif/heif.h>
#include <tiffio.h>
#include <gdiplus.h>
namespace gd = Gdiplus;
namespace {
using View = std::span<const uint8_t>;
struct Source : Frame {
    Bytes icc;
    int orientation = 1, primaries = 1, transfer = 13;
    void allocate(int width, int height) {
        if (width <= 0 || height <= 0 || width > 65535 || height > 65535 ||
            uint64_t(width) * height > 160000000)
            throw L"图片过大或尺寸无效";
        w = width;
        h = height;
        data.resize(size_t(w) * h);
    }
    void set8(size_t i, const uint8_t *p) {
        auto v = data.data() + i;
        v->r = p[0] * 257;
        v->g = p[1] * 257;
        v->b = p[2] * 257;
        v->a = p[3] * 257;
    }
};
uint32_t u32(const uint8_t *p, bool le) {
    uint32_t n = 0;
    for (int j = 0; j < 4; ++j)
        n = (n << 8) + p[le ? 3 - j : j];
    return n;
}
int exif(View v) {
    if (v.size() >= 6 && !memcmp(v.data(), "Exif\0\0", 6))
        v = v.subspan(6);
    if (v.size() < 8)
        return 1;
    bool le = v[0] == 'I';
    auto read = [&](size_t i) { return (v[i + int(le)] << 8) + v[i + int(!le)]; };
    size_t off = u32(v.data() + 4, le);
    if (off + 2 > v.size() || read(2) != 42)
        return 1;
    int n = read(off);
    for (size_t i = off + 2; n-- > 0 && i + 12 <= v.size(); i += 12)
        if (read(i) == 274 && read(i + 2) == 3)
            return std::clamp(read(i + 8), 1, 8);
    return 1;
}
struct Jpeg {
    tjhandle h;
    explicit Jpeg(int kind) : h(tj3Init(kind)) {
        if (!h)
            throw L"JPEG 初始化失败";
    }
    ~Jpeg() { tj3Destroy(h); }
};
void jpg(Source &s, View v) {
    Jpeg j(TJINIT_DECOMPRESS);
    auto h = j.h;
    tj3Set(h, TJPARAM_SAVEMARKERS, 2);
    tj3Set(h, TJPARAM_MAXPIXELS, 160000000);
    if (tj3DecompressHeader(h, v.data(), v.size()) < 0)
        throw L"无法读取 JPEG";
    s.allocate(tj3Get(h, TJPARAM_JPEGWIDTH), tj3Get(h, TJPARAM_JPEGHEIGHT));
    unsigned char *profile = nullptr;
    size_t n = 0;
    tj3GetICCProfile(h, &profile, &n);
    if (profile) {
        std::unique_ptr<unsigned char, decltype(&tj3Free)> free(profile, tj3Free);
        s.icc.assign(profile, profile + n);
    }
    for (size_t i = 2; i + 4 <= v.size() && v[i] == 255;) {
        if (v[i + 1] == 218 || v[i + 1] == 217)
            break;
        if (v[i + 1] == 255) {
            ++i;
            continue;
        }
        size_t len = v[i + 2] * 256 + v[i + 3];
        if (len < 2 || i + 2 + len > v.size())
            break;
        if (v[i + 1] == 225 && len >= 8 && !memcmp(v.data() + i + 4, "Exif\0\0", 6))
            s.orientation = exif(v.subspan(i + 4, len - 2));
        i += 2 + len;
    }
    Bytes raw(s.data.size() * 4);
    if (tj3Decompress8(h, v.data(), v.size(), raw.data(), 0, TJPF_RGBA) < 0)
        throw L"无法解码 JPEG，请导出 RGB 格式";
    for (size_t i = 0; i < s.data.size(); ++i)
        s.set8(i, &raw[i * 4]);
}
void webp(Source &s, View v) {
    int w = 0, h = 0;
    if (!WebPGetInfo(v.data(), v.size(), &w, &h))
        throw L"无法读取 WebP";
    s.allocate(w, h);
    Bytes raw(s.data.size() * 4);
    if (!WebPDecodeRGBAInto(v.data(), v.size(), raw.data(), raw.size(), w * 4))
        throw L"不支持此 WebP 图片";
    for (size_t i = 0; i < s.data.size(); ++i)
        s.set8(i, &raw[i * 4]);
    for (size_t i = 12; i + 8 <= v.size();) {
        auto p = v.data() + i;
        size_t n = u32(p + 4, true);
        if (i + 8 + n > v.size())
            break;
        if (!memcmp(p, "ICCP", 4))
            s.icc.assign(p + 8, p + 8 + n);
        if (!memcmp(p, "EXIF", 4))
            s.orientation = exif(v.subspan(i + 8, n));
        i += 8 + n + (n & 1);
    }
}
struct PngReader {
    View input;
    png_structp p = png_create_read_struct(PNG_LIBPNG_VER_STRING, nullptr, nullptr, nullptr);
    png_infop info = p ? png_create_info_struct(p) : nullptr;
    std::vector<png_bytep> rows;
    ~PngReader() {
        if (p)
            png_destroy_read_struct(&p, &info, nullptr);
    }
};
void png(Source &s, View v) {
    PngReader reader{v};
    auto p = reader.p;
    auto info = reader.info;
    if (!info || setjmp(png_jmpbuf(p)))
        throw L"PNG 数据损坏";
    png_set_read_fn(p, &reader.input, [](png_structp p, png_bytep data, png_size_t n) {
        auto &rest = *(View *)png_get_io_ptr(p);
        if (n > rest.size())
            png_error(p, "Truncated PNG");
        memcpy(data, rest.data(), n);
        rest = rest.subspan(n);
    });
    png_read_info(p, info);
    s.allocate(png_get_image_width(p, info), png_get_image_height(p, info));
    png_charp name = nullptr;
    int comp;
    png_bytep profile = nullptr;
    png_uint_32 len = 0;
    if (png_get_iCCP(p, info, &name, &comp, &profile, &len))
        s.icc.assign(profile, profile + len);
    if (png_get_eXIf_1(p, info, &len, &profile))
        s.orientation = exif({profile, len});
    png_byte cp, tc, mc, range;
    if (png_get_cICP(p, info, &cp, &tc, &mc, &range)) {
        s.primaries = cp;
        s.transfer = tc;
    }
    int color = png_get_color_type(p, info);
    if (color == PNG_COLOR_TYPE_PALETTE)
        png_set_palette_to_rgb(p);
    if (color == PNG_COLOR_TYPE_GRAY || color == PNG_COLOR_TYPE_GRAY_ALPHA)
        png_set_gray_to_rgb(p);
    if (png_get_valid(p, info, PNG_INFO_tRNS))
        png_set_tRNS_to_alpha(p);
    else if (!(color & PNG_COLOR_MASK_ALPHA))
        png_set_add_alpha(p, 65535, PNG_FILLER_AFTER);
    png_set_expand_16(p);
    png_set_swap(p);
    png_set_interlace_handling(p);
    png_read_update_info(p, info);
    if (png_get_rowbytes(p, info) != s.w * sizeof(Pixel))
        throw L"不支持的 PNG 格式";
    for (int y = 0; y < s.h; ++y)
        reader.rows.push_back((uint8_t *)&s.data[y * s.w]);
    png_read_image(p, reader.rows.data());
}
void heic(Source &s, View bytes) {
    std::unique_ptr<heif_context, decltype(&heif_context_free)> ctx(heif_context_alloc(), heif_context_free);
    heif_image_handle *raw = nullptr;
    if (!ctx ||
        heif_context_read_from_memory_without_copy(ctx.get(), bytes.data(), bytes.size(), nullptr).code ||
        heif_context_get_primary_image_handle(ctx.get(), &raw).code)
        throw L"无法读取 HEIC 主图";
    std::unique_ptr<heif_image_handle, decltype(&heif_image_handle_release)> handle(
        raw, heif_image_handle_release);
    s.allocate(heif_image_handle_get_width(raw), heif_image_handle_get_height(raw));
    size_t n = heif_image_handle_get_raw_color_profile_size(raw);
    if (n && n <= 32 * 1024 * 1024) {
        s.icc.resize(n);
        if (heif_image_handle_get_raw_color_profile(raw, s.icc.data()).code)
            s.icc.clear();
    }
    heif_color_profile_nclx *nclx = nullptr;
    if (!heif_image_handle_get_nclx_color_profile(raw, &nclx).code && nclx) {
        s.primaries = nclx->color_primaries;
        s.transfer = nclx->transfer_characteristics;
        heif_nclx_color_profile_free(nclx);
    }
    bool high = heif_image_handle_get_luma_bits_per_pixel(raw) > 8;
    heif_image *img = nullptr;
    if (heif_decode_image(raw, &img, heif_colorspace_RGB,
                          high ? heif_chroma_interleaved_RRGGBBAA_LE : heif_chroma_interleaved_RGBA, nullptr)
            .code)
        throw L"无法解码此 HEIF，支持 HEVC 编码的 HEIC";
    std::unique_ptr<heif_image, decltype(&heif_image_release)> image(img, heif_image_release);
    s.allocate(heif_image_get_primary_width(img), heif_image_get_primary_height(img));
    size_t stride = 0;
    auto data = heif_image_get_plane_readonly2(img, heif_channel_interleaved, &stride);
    int depth = heif_image_get_bits_per_pixel_range(img, heif_channel_interleaved);
    if (!data || stride < size_t(s.w) * (high ? 8 : 4) || depth < 8 || depth > 16)
        throw L"HEIC 位深无效";
    uint32_t max = (1u << depth) - 1;
    auto expand = [&](uint32_t v) { return uint16_t((std::min(v, max) * 65535 + max / 2) / max); };
    for (int y = 0; y < s.h; ++y) {
        auto row = data + y * stride;
        for (int x = 0; x < s.w; ++x) {
            if (high) {
                auto p = (const uint16_t *)row + x * 4;
                s.data[y * s.w + x] = {expand(p[0]), expand(p[1]), expand(p[2]), expand(p[3])};
            } else
                s.set8(y * s.w + x, row + x * 4);
        }
    }
}
void readTiff(Source &s, const fs::path &file) {
    std::unique_ptr<TIFF, decltype(&TIFFClose)> ptr(TIFFOpenW(file.c_str(), "r"), TIFFClose);
    auto t = ptr.get();
    if (!t)
        throw L"无法打开 TIFF";
    uint32_t w = 0, h = 0, sz = 0;
    void *icc = nullptr;
    TIFFGetField(t, TIFFTAG_IMAGEWIDTH, &w);
    TIFFGetField(t, TIFFTAG_IMAGELENGTH, &h);
    s.allocate(w, h);
    if (TIFFGetField(t, TIFFTAG_ICCPROFILE, &sz, &icc) && icc && sz < 32 * 1024 * 1024)
        s.icc.assign((uint8_t *)icc, (uint8_t *)icc + sz);
    uint16_t fmt = 0, bits = 0, channels = 0, planar = 0, orientation = 1, photo = 0, extra = 0,
             *extras = nullptr;
    TIFFGetFieldDefaulted(t, TIFFTAG_ORIENTATION, &orientation);
    TIFFGetFieldDefaulted(t, TIFFTAG_BITSPERSAMPLE, &bits);
    TIFFGetFieldDefaulted(t, TIFFTAG_SAMPLEFORMAT, &fmt);
    TIFFGetFieldDefaulted(t, TIFFTAG_PLANARCONFIG, &planar);
    TIFFGetFieldDefaulted(t, TIFFTAG_SAMPLESPERPIXEL, &channels);
    TIFFGetField(t, TIFFTAG_PHOTOMETRIC, &photo);
    TIFFGetField(t, TIFFTAG_EXTRASAMPLES, &extra, &extras);
    s.orientation = orientation;
    bool alpha = extra && extras && extras[0] != EXTRASAMPLE_UNSPECIFIED && channels >= 4;
    if (!TIFFIsTiled(t) && fmt == SAMPLEFORMAT_UINT && planar == PLANARCONFIG_CONTIG &&
        photo == PHOTOMETRIC_RGB && (bits == 8 || bits == 16) && channels >= 3) {
        auto size = TIFFScanlineSize64(t);
        if (size < uint64_t(w) * channels * (bits / 8) || size > 268435456)
            throw L"TIFF 行长度无效";
        Bytes row(size);
        for (unsigned y = 0; y < h; ++y) {
            if (TIFFReadScanline(t, row.data(), y, 0) < 0)
                throw L"无法读取 TIFF 像素";
            for (unsigned x = 0; x < w; ++x) {
                auto val = [&](size_t i) {
                    i += size_t(x) * channels;
                    return uint16_t(bits == 8 ? row[i] * 257 : reinterpret_cast<uint16_t *>(row.data())[i]);
                };
                uint16_t a = alpha ? val(3) : 65535;
                auto c = [&](int i) {
                    return a && alpha && extras[0] == EXTRASAMPLE_ASSOCALPHA
                               ? uint16_t(std::min(65535u, val(i) * 65535u / a))
                               : val(i);
                };
                s.data[y * w + x] = {c(0), c(1), c(2), a};
            }
        }
    } else {
        std::vector<uint32_t> r(size_t(w) * h);
        TIFFSetField(t, TIFFTAG_ORIENTATION, ORIENTATION_TOPLEFT);
        if (!TIFFReadRGBAImageOriented(t, w, h, r.data(), ORIENTATION_TOPLEFT, 1))
            throw L"不支持此 TIFF 格式";
        for (size_t i = 0; i < r.size(); ++i) {
            auto p = (uint8_t *)&r[i];
            if (p[3] && p[3] < 255)
                for (int k = 0; k < 3; ++k)
                    p[k] = std::min(255, p[k] * 255 / p[3]);
            s.set8(i, p);
        }
    }
}
struct Tables {
    float linear[65536];
    uint8_t srgb[65536];
    Tables() {
        for (int i = 0; i <= 65535; ++i) {
            double x = i / 65535.;
            linear[i] = x <= .04045 ? x / 12.92 : pow((x + .055) / 1.055, 2.4);
            srgb[i] = uint8_t(255 * (x <= .0031308 ? 12.92 * x : 1.055 * pow(x, 1 / 2.4) - .055) + .5);
        }
    }
} const lut;
struct Profile {
    cmsHPROFILE h;
    ~Profile() {
        if (h)
            cmsCloseProfile(h);
    }
};
void color(Source &s) {
    bool pq = s.transfer == 16, hlg = s.transfer == 18;
    if (!s.icc.empty() && !pq && !hlg) {
        Profile input{cmsOpenProfileFromMem(s.icc.data(), (uint32_t)s.icc.size())},
            out{cmsCreate_sRGBProfile()};
        if (!input.h)
            throw L"源 ICC 色彩配置无效";
        if (cmsGetColorSpace(input.h) == cmsSigRgbData) {
            wchar_t name[180] = {};
            cmsGetProfileInfo(input.h, cmsInfoDescription, "en", "US", name, sizeof(name));
            s.label = *name ? name : L"RGB ICC";
            auto transform = cmsCreateTransform(input.h, TYPE_RGBA_16, out.h, TYPE_RGBA_16,
                                                INTENT_RELATIVE_COLORIMETRIC, cmsFLAGS_COPY_ALPHA);
            if (!transform)
                throw L"无法转换此色彩空间";
            cmsDoTransform(transform, s.data.data(), s.data.data(), uint32_t(s.data.size()));
            cmsDeleteTransform(transform);
            return;
        }
    }
    bool p3 = s.primaries == 12, wide = s.primaries == 9;
    if (!p3 && !wide && !pq && !hlg && s.transfer == 13) {
        s.label = L"sRGB（默认）";
        return;
    }
    s.label = pq ? L"HDR · PQ" : hlg ? L"HDR · HLG" : p3 ? L"Display P3" : wide ? L"BT.2020" : L"RGB";
    std::vector<double> linear(65536);
    for (int i = 0; i < 65536; i++) {
        double v = i / 65535., y = lut.linear[i];
        if (pq) {
            double x = pow(v, 32. / 2523);
            y = 10000. / 203 *
                pow(std::max(0., x - 3424. / 4096) / (2413. / 128 - 2392. / 128 * x), 16384. / 2610);
        } else if (hlg)
            y = 1000. / 203 *
                pow(v <= .5 ? v * v / 3 : (exp((v - .55991073) / .17883277) + .28466892) / 12, 1.2);
        else if (s.transfer == 1 || s.transfer == 14 || s.transfer == 15)
            y = v < .081 ? v / 4.5 : pow((v + .099) / 1.099, 1 / .45);
        else if (s.transfer == 8)
            y = v;
        linear[i] = y;
    }
    for (auto &p : s.data) {
        double a = linear[p.r], b = linear[p.g], c = linear[p.b], r = a, g = b, z = c;
        if (p3) {
            r = 1.22494 * a - .22494 * b;
            g = -.042057 * a + 1.042057 * b;
            z = -.019638 * a - .078636 * b + 1.098274 * c;
        } else if (wide) {
            r = 1.66049 * a - .58764 * b - .07285 * c;
            g = -.12455 * a + 1.1329 * b - .00835 * c;
            z = -.01815 * a - .10058 * b + 1.11873 * c;
        }
        double peak = std::max({r, g, z}), scale = 1;
        if ((pq || hlg) && peak > .5)
            scale = (1 - .5 * exp(1 - 2 * peak)) / peak;
        auto map = [&](double x) {
            x = std::clamp(x * scale, 0., 1.);
            return uint16_t(65535 * (x <= .0031308 ? 12.92 * x : 1.055 * pow(x, 1 / 2.4) - .055) + .5);
        };
        p = {map(r), map(g), map(z), p.a};
    }
}
Bytes read(const fs::path &path) {
    if (path.empty()) {
        auto res = FindResourceW(nullptr, MAKEINTRESOURCEW(10), RT_RCDATA);
        if (!res)
            throw L"示例照片不可用";
        auto data = (uint8_t *)LockResource(LoadResource(nullptr, res));
        return {data, data + SizeofResource(nullptr, res)};
    }
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    auto size = file.tellg();
    if (!file || size < 8 || size > 1024ll * 1024 * 1024)
        throw L"无法读取文件或文件超过 1 GB";
    Bytes bytes(static_cast<size_t>(size));
    file.seekg(0);
    if (!file.read((char *)bytes.data(), bytes.size()))
        throw L"无法读取图片";
    return bytes;
}
} // namespace
Frame load(const fs::path &path, int edge) {
    Source s;
    auto ext = path.extension().wstring();
    for (auto &c : ext)
        c = towlower(c);
    if (ext == L".tif" || ext == L".tiff")
        readTiff(s, path);
    else {
        auto v = read(path);
        if (v[0] == 255 && v[1] == 216)
            jpg(s, v);
        else if (!png_sig_cmp(v.data(), 0, 8))
            png(s, v);
        else if (!memcmp(v.data(), "RIFF", 4))
            webp(s, v);
        else if (!memcmp(v.data() + 4, "ftyp", 4))
            heic(s, v);
        else
            throw L"无法识别图片，请选择 JPEG、PNG、HEIC、WebP 或 TIFF";
    }
    color(s);
    bool flip = s.orientation >= 5 && s.orientation <= 8;
    s.origW = flip ? s.h : s.w;
    s.origH = flip ? s.w : s.h;
    double scale = edge ? std::min(1., double(edge) / std::max(s.w, s.h)) : 1;
    if (s.orientation == 1 && scale == 1)
        return std::move(static_cast<Frame &>(s));
    Frame f;
    f.w = std::max(1, int(s.origW * scale));
    f.h = std::max(1, int(s.origH * scale));
    f.origW = s.origW;
    f.origH = s.origH;
    f.label = s.label;
    f.data.resize(size_t(f.w) * f.h);
    auto sourceAt = [&](int a, int b) {
        int u = flip ? b : a, v = flip ? a : b;
        if (s.orientation == 2 || s.orientation == 3 || s.orientation == 7 || s.orientation == 8)
            u = s.w - 1 - u;
        if (s.orientation == 3 || s.orientation == 4 || s.orientation == 6 || s.orientation == 7)
            v = s.h - 1 - v;
        return s.data[v * s.w + u];
    };
    // Average each preview footprint in linear light with alpha weighting.
    for (int y = 0; y < f.h; ++y) {
        int top = int(int64_t(y) * s.origH / f.h), bottom = int(int64_t(y + 1) * s.origH / f.h);
        for (int x = 0; x < f.w; ++x) {
            int left = int(int64_t(x) * s.origW / f.w), right = int(int64_t(x + 1) * s.origW / f.w);
            auto &out = f.data[y * f.w + x];
            if (right == left + 1 && bottom == top + 1) {
                out = sourceAt(left, top);
                continue;
            }
            double R = 0, G = 0, B = 0, A = 0;
            for (int yy = top; yy < bottom; ++yy)
                for (int xx = left; xx < right; ++xx) {
                    auto p = sourceAt(xx, yy);
                    R += lut.linear[p.r] * p.a;
                    G += lut.linear[p.g] * p.a;
                    B += lut.linear[p.b] * p.a;
                    A += p.a;
                }
            if (A == 0)
                continue;
            auto channel = [&](double v) {
                return uint16_t(lut.srgb[std::clamp(int(v / A * 65535 + .5), 0, 65535)] * 257);
            };
            out = {channel(R), channel(G), channel(B), uint16_t(A / ((right - left) * (bottom - top)) + .5)};
        }
    }
    return f;
}
Output process(const Frame &f, Adjustment adj, bool png, Histogram *hist) {
    Output img{f.w, f.h, Bytes(f.data.size() * 4)};
    float exposure = std::exp2(adj.ev / 100.f), shadow = adj.shadows * .018f;
    if (hist)
        *hist = {};
    for (size_t i = 0; i < f.data.size(); ++i) {
        auto p = f.data[i];
        float r = lut.linear[p.r], g = lut.linear[p.g], b = lut.linear[p.b], alpha = p.a / 65535.f;
        float q = 1 - (.2126f * r + .7152f * g + .0722f * b);
        q *= q;
        q *= q;
        q *= q;
        float boost = exposure * (1 + shadow * q),
              gain = boost / (1 + std::max(0.f, boost - 1) * std::max({r, g, b}));
        float mul = gain * (png ? 1 : alpha) * 65535, base = (png ? 0 : 1 - alpha) * 65535 + .5f;
        auto c = [&](float v) { return lut.srgb[std::clamp(int(v * mul + base), 0, 65535)]; };
        auto dest = img.bgra.data() + 4 * i;
        dest[0] = c(b);
        dest[1] = c(g);
        dest[2] = c(r);
        dest[3] = png ? uint8_t(alpha * 255 + .5f) : 255;
        if (hist && dest[3] && i % 5 == 0)
            for (int k = 0; k < 3; k++)
                (*hist)[2 - k][dest[k] / 2]++;
    }
    return img;
}
wstring evText(int v) {
    wchar_t txt[40];
    swprintf(txt, 40, L"%ls%.2f EV", v > 0 ? L"+" : L"", v / 100.);
    return txt;
}
void encode(const Output &im, const fs::path &path, bool pngOut) {
    Bytes out;
    if (pngOut) {
        png_image png{};
        png.version = PNG_IMAGE_VERSION;
        png.width = im.w;
        png.height = im.h;
        png.format = PNG_FORMAT_BGRA;
        size_t n = 0;
        if (!png_image_write_to_memory(&png, nullptr, &n, 0, im.bgra.data(), 0, nullptr))
            throw L"PNG 编码失败";
        out.resize(n);
        if (!png_image_write_to_memory(&png, out.data(), &n, 0, im.bgra.data(), 0, nullptr))
            throw L"PNG 编码失败";
        out.resize(n);
    } else {
        Jpeg j(TJINIT_COMPRESS);
        auto h = j.h;
        tj3Set(h, TJPARAM_QUALITY, 96);
        tj3Set(h, TJPARAM_SUBSAMP, TJSAMP_444);
        Profile rgb{cmsCreate_sRGBProfile()};
        uint32_t size = 0;
        if (!cmsSaveProfileToMem(rgb.h, nullptr, &size))
            throw L"生成 sRGB 配置失败";
        Bytes profile(size);
        cmsSaveProfileToMem(rgb.h, profile.data(), &size);
        if (tj3SetICCProfile(h, profile.data(), size))
            throw L"无法嵌入 sRGB";
        unsigned char *buf = nullptr;
        size_t n = 0;
        int code = tj3Compress8(h, im.bgra.data(), im.w, 0, im.h, TJPF_BGRA, &buf, &n);
        std::unique_ptr<unsigned char, decltype(&tj3Free)> free(buf, tj3Free);
        if (code < 0)
            throw L"JPEG 编码失败";
        out.assign(buf, buf + n);
    }
    auto handle =
        CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (handle == INVALID_HANDLE_VALUE)
        throw L"无法创建输出文件，请检查路径、重名和权限";
    DWORD n = 0;
    bool ok = out.size() <= MAXDWORD && WriteFile(handle, out.data(), DWORD(out.size()), &n, nullptr) &&
              n == out.size();
    if (!CloseHandle(handle) || !ok) {
        DeleteFileW(path.c_str());
        throw L"写入失败，请检查剩余空间";
    }
}
