// SPDX-License-Identifier: GPL-3.0-or-later
#include "media/picture.h"

#include <propidl.h>
#include <wincodec.h>
#include <wrl/client.h>

#include <algorithm>
#include <cstdlib>
#include <utility>

namespace media::picture {

using Microsoft::WRL::ComPtr;

namespace {

constexpr size_t kMaxPixels = 32'000'000;  // of all kept pictures of a store (128 MB)

// How a photo has to be turned, as cameras store it
WICBitmapTransformOptions Turn(IWICBitmapFrameDecode* frame) {
    ComPtr<IWICMetadataQueryReader> reader;
    if (FAILED(frame->GetMetadataQueryReader(&reader))) return WICBitmapTransformRotate0;
    PROPVARIANT value;
    PropVariantInit(&value);
    int orientation = 1;
    for (const wchar_t* place : {L"/app1/ifd/{ushort=274}", L"/ifd/{ushort=274}"})
        if (SUCCEEDED(reader->GetMetadataByName(place, &value)) && value.vt == VT_UI2) {
            orientation = value.uiVal;
            break;
        }
    PropVariantClear(&value);
    constexpr int options[] = {0, 0, WICBitmapTransformFlipHorizontal, WICBitmapTransformRotate180, WICBitmapTransformFlipVertical,
                               WICBitmapTransformRotate270 | WICBitmapTransformFlipHorizontal, WICBitmapTransformRotate90,
                               WICBitmapTransformRotate90 | WICBitmapTransformFlipHorizontal, WICBitmapTransformRotate270};
    return static_cast<WICBitmapTransformOptions>(orientation >= 1 && orientation <= 8 ? options[orientation] : 0);
}

}  // namespace

Drawing Decode(IStream* file, const Look& look) {
    ComPtr<IWICImagingFactory> factory;
    ComPtr<IWICBitmapDecoder> decoder;
    ComPtr<IWICBitmapFrameDecode> frame;
    UINT width = 0, height = 0;
    if (!file || FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory))) ||
        FAILED(factory->CreateDecoderFromStream(file, nullptr, WICDecodeMetadataCacheOnDemand, &decoder)) ||
        FAILED(decoder->GetFrame(0, &frame)) || FAILED(frame->GetSize(&width, &height)) || !width || !height)
        return {};
    constexpr double kMaxSource = 200e6, kMaxHeight = 6000;
    if (static_cast<double>(width) * height > kMaxSource) return {};
    const WICBitmapTransformOptions turn = Turn(frame.Get());
    const bool sideways = turn & WICBitmapTransformRotate90;  // also part of 270
    const double w = sideways ? height : width, h = sideways ? width : height, natural = w * look.percent / 100;
    const double scale = std::min({look.percent / 100., look.width / w, kMaxHeight / h});
    const UINT toWidth = std::max(1u, static_cast<UINT>(width * scale)), toHeight = std::max(1u, static_cast<UINT>(height * scale));

    ComPtr<IWICFormatConverter> converter;
    ComPtr<IWICBitmapScaler> scaler;
    ComPtr<IWICBitmapFlipRotator> rotator;
    ComPtr<IWICBitmap> scaled;
    // Convert first, so that colors of a palette are mixed correctly. Keep the result, because turning reads it many times.
    if (FAILED(factory->CreateFormatConverter(&converter)) ||
        FAILED(converter->Initialize(frame.Get(), GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom)) ||
        FAILED(factory->CreateBitmapScaler(&scaler)) || FAILED(scaler->Initialize(converter.Get(), toWidth, toHeight, WICBitmapInterpolationModeFant)) ||
        FAILED(factory->CreateBitmapFromSource(scaler.Get(), WICBitmapCacheOnLoad, &scaled)) ||
        FAILED(factory->CreateBitmapFlipRotator(&rotator)) || FAILED(rotator->Initialize(scaled.Get(), turn)) ||
        FAILED(rotator->GetSize(&width, &height)))
        return {};
    auto picture = std::make_shared<Picture>();
    picture->width = static_cast<int>(width);
    picture->height = static_cast<int>(height);
    picture->pixels.resize(static_cast<size_t>(width) * height);
    const UINT stride = width * sizeof(DWORD);
    if (FAILED(rotator->CopyPixels(nullptr, stride, stride * height, reinterpret_cast<BYTE*>(picture->pixels.data())))) return {};
    return {std::move(picture), static_cast<int>(natural)};
}

// The two views can have different widths, so a picture that is too wide for them is kept for each width.
std::wstring Store::Key(const std::wstring& source, const Look& look, int width) {
    return std::to_wstring(look.dark) + L' ' + std::to_wstring(look.back) + L' ' + std::to_wstring(look.fore) + L' ' + std::to_wstring(look.percent) + L' ' +
           std::to_wstring(width) + L'\n' + source;
}

void Store::RemoveOld() {
    size_t pixels = 0;
    for (const auto& [key, entry] : entries_)
        if (entry.picture) pixels += entry.picture->pixels.size();
    while (pixels > kMaxPixels) {
        auto oldest = entries_.end();
        int count = 0;
        for (auto it = entries_.begin(); it != entries_.end(); ++it) {
            if (!it->second.picture) continue;
            ++count;
            if (oldest == entries_.end() || it->second.used < oldest->second.used) oldest = it;
        }
        if (count < 2) return;
        pixels -= oldest->second.picture->pixels.size();
        entries_.erase(oldest);
    }
}

void Store::Finish(const Drawing& drawing) {
    busy_ = false;
    if (requests_.empty()) return;
    const Request done = std::move(requests_.front());
    requests_.pop_front();
    if (drawing.unavailable) {
        unavailable_ = true;
        requests_.clear();
    } else {
        const Entry entry{!drawing.picture, drawing.natural, done.look.width, drawing.picture, ++time_};
        // One that fits is the same for every width.
        const bool fits = entry.picture && entry.natural <= done.look.width;
        entries_[fits ? Key(done.source, done.look, 0) : done.key] = entry;
        RemoveOld();
    }
    if (changed_) changed_();
    MakeNext();
}

void Store::MakeNext() {
    if (busy_ || requests_.empty()) return;
    busy_ = true;
    make_(requests_.front().source, requests_.front().look, [this](const Drawing& drawing) { Finish(drawing); });
}

Result Store::Find(const std::wstring& source, const Look& look, bool make) {
    if (unavailable_) return {State::Failed, nullptr};
    const std::wstring whole = Key(source, look, 0), key = Key(source, look, look.width);
    if (const auto it = entries_.find(whole); it != entries_.end() && it->second.natural <= look.width) {
        it->second.used = ++time_;
        return {State::Ready, it->second.picture};
    }
    if (const auto it = entries_.find(key); it != entries_.end()) {
        it->second.used = ++time_;
        return {it->second.failed ? State::Failed : State::Ready, it->second.picture};
    }
    if (make) {
        // While the window is being resized, only the last width counts.
        bool wanted = false;
        for (auto it = requests_.begin(); it != requests_.end();) {
            const bool first = busy_ && it == requests_.begin();
            wanted = wanted || it->key == key;
            if (!first && it->key != key && Key(it->source, it->look, 0) == whole) it = requests_.erase(it);
            else ++it;
        }
        if (!wanted) requests_.push_back({key, source, look});
        MakeNext();
    }
    // Until then, use the picture of the nearest other width.
    const Entry* nearest = nullptr;
    for (const auto& [other, entry] : entries_)
        if (entry.picture && other == Key(source, look, entry.natural <= entry.width ? 0 : entry.width) &&
            (!nearest || std::abs(entry.width - look.width) < std::abs(nearest->width - look.width)))
            nearest = &entry;
    if (nearest) return {State::Ready, nearest->picture};
    return {};
}

void Store::Close() {
    requests_.clear();
    changed_ = nullptr;
    unavailable_ = true;
}

}  // namespace media::picture
