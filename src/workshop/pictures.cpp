#include "workshop/pictures.h"
#include <windows.h>
#include <algorithm>
#include <wincodec.h>
#include <wrl/client.h>

namespace workshop {

namespace {
    template <class T> using P = Microsoft::WRL::ComPtr<T>;
    constexpr UINT kWhole = 1600, kSmall = 480, kLargest = 16384;
    constexpr size_t kMostBytes = 780000;  // the bucket takes a little more

    // COM for as long as it is needed, in whatever thread this is.
    struct Com {
        const HRESULT r = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        ~Com() { if (SUCCEEDED(r)) CoUninitialize(); }
    };

    P<IWICImagingFactory> factory() {
        P<IWICImagingFactory> f;
        CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&f));
        return f;
    }

    // In this format, and no longer than most on any side.
    P<IWICBitmapSource> sized(IWICImagingFactory* f, IWICBitmapSource* from, UINT most, const WICPixelFormatGUID& format) {
        UINT w = 0, h = 0;
        P<IWICFormatConverter> converter;
        if (FAILED(from->GetSize(&w, &h)) || !w || !h || w > kLargest || h > kLargest || FAILED(f->CreateFormatConverter(&converter))
            || FAILED(converter->Initialize(from, format, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom))) return nullptr;
        if (std::max(w, h) <= most) return converter;
        const double k = double(most) / std::max(w, h);
        P<IWICBitmapScaler> scaler;
        if (FAILED(f->CreateBitmapScaler(&scaler))
            || FAILED(scaler->Initialize(converter.Get(), std::max(1u, UINT(w * k + .5)), std::max(1u, UINT(h * k + .5)), WICBitmapInterpolationModeFant))) return nullptr;
        return scaler;
    }

    std::string jpegOf(IWICImagingFactory* f, IWICBitmapSource* from, float quality) {
        P<IStream> out;
        P<IWICBitmapEncoder> encoder;
        P<IWICBitmapFrameEncode> frame;
        P<IPropertyBag2> options;
        if (FAILED(CreateStreamOnHGlobal(nullptr, TRUE, &out)) || FAILED(f->CreateEncoder(GUID_ContainerFormatJpeg, nullptr, &encoder))
            || FAILED(encoder->Initialize(out.Get(), WICBitmapEncoderNoCache)) || FAILED(encoder->CreateNewFrame(&frame, &options))) return "";
        PROPBAG2 name{};
        name.pstrName = const_cast<wchar_t*>(L"ImageQuality");
        VARIANT v{};
        v.vt = VT_R4;
        v.fltVal = quality;
        UINT w = 0, h = 0;
        WICPixelFormatGUID format = GUID_WICPixelFormat24bppBGR;
        if (FAILED(options->Write(1, &name, &v)) || FAILED(frame->Initialize(options.Get())) || FAILED(from->GetSize(&w, &h)) || FAILED(frame->SetSize(w, h))
            || FAILED(frame->SetPixelFormat(&format)) || FAILED(frame->WriteSource(from, nullptr)) || FAILED(frame->Commit()) || FAILED(encoder->Commit())) return "";
        STATSTG about{};
        if (FAILED(out->Stat(&about, STATFLAG_NONAME)) || FAILED(out->Seek({}, STREAM_SEEK_SET, nullptr))) return "";
        std::string bytes(size_t(about.cbSize.QuadPart), 0);
        ULONG got = 0;
        if (FAILED(out->Read(bytes.data(), ULONG(bytes.size()), &got)) || got != bytes.size()) return "";
        return bytes;
    }

    // Kept whole in memory: it is encoded more than once.
    std::string shrunk(IWICImagingFactory* f, IWICBitmapSource* from, UINT side) {
        const P<IWICBitmapSource> s = sized(f, from, side, GUID_WICPixelFormat24bppBGR);
        P<IWICBitmap> whole;
        if (!s || FAILED(f->CreateBitmapFromSource(s.Get(), WICBitmapCacheOnLoad, &whole))) return "";
        for (const float quality : {.88f, .75f, .6f, .4f, .2f})
            if (const std::string j = jpegOf(f, whole.Get(), quality); j.empty() || j.size() <= kMostBytes) return j;
        return "";
    }
}

std::optional<Picture> readyToShare(const std::filesystem::path& file) {
    const Com com;
    const auto f = factory();
    P<IWICBitmapDecoder> decoder;
    P<IWICBitmapFrameDecode> frame;
    if (!f || FAILED(f->CreateDecoderFromFilename(file.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &decoder)) || FAILED(decoder->GetFrame(0, &frame))) return {};
    Picture p{shrunk(f.Get(), frame.Get(), kWhole), shrunk(f.Get(), frame.Get(), kSmall)};
    if (p.whole.empty() || p.reduced.empty()) return {};
    return p;
}

std::optional<Pixels> openPicture(const std::string& jpeg) {
    const Com com;
    const auto f = factory();
    P<IWICStream> in;
    P<IWICBitmapDecoder> decoder;
    P<IWICBitmapFrameDecode> frame;
    // only the decoder of JPEG: what comes from others does not choose which one opens it
    if (!f || jpeg.empty() || FAILED(f->CreateStream(&in)) || FAILED(in->InitializeFromMemory(reinterpret_cast<BYTE*>(const_cast<char*>(jpeg.data())), DWORD(jpeg.size())))
        || FAILED(f->CreateDecoder(GUID_ContainerFormatJpeg, nullptr, &decoder)) || FAILED(decoder->Initialize(in.Get(), WICDecodeMetadataCacheOnDemand))
        || FAILED(decoder->GetFrame(0, &frame))) return {};
    const auto s = sized(f.Get(), frame.Get(), kWhole, GUID_WICPixelFormat32bppBGRA);
    UINT w = 0, h = 0;
    if (!s || FAILED(s->GetSize(&w, &h))) return {};
    Pixels p{int(w), int(h), std::vector<unsigned char>(size_t(w) * h * 4)};
    if (FAILED(s->CopyPixels(nullptr, w * 4, UINT(p.bytes.size()), p.bytes.data()))) return {};
    return p;
}

}
