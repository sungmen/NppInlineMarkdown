// SPDX-License-Identifier: GPL-3.0-or-later
// Diagrams and images in the overlay: drawn over the lines of their source and the space made below it.
#include <algorithm>

#include "image.h"
#include "link.h"
#include "mermaid.h"
#include "overlay.h"
#include "overlay_color.h"
#include "space.h"

namespace overlay {

Overlay::Block* Overlay::FindBlock(Sci_Position line) {
    const int state = State(line);
    const bool code = markdown::InCode(state) || (line > 0 && markdown::InCode(State(line - 1)));
    auto it = blocks_.upper_bound(line);
    if (it != blocks_.begin() && line <= std::prev(it)->second.last) return &std::prev(it)->second;

    const markdown::Source source{static_cast<int>(Sci(SCI_GETLINECOUNT)), [&](int l) { return LineText(l); }, [&](int l) { return State(l); }};
    const auto codepage = static_cast<UINT>(Sci(SCI_GETCODEPAGE));
    if (!code) {
        const markdown::ImageLine alone = markdown::ImageAlone(source, static_cast<int>(line), *references_);
        const link::Target target = alone.column < 0 || folder_.empty() ? link::Target{} : link::Parse(link::Wide(alone.address, codepage));
        if (target.kind != link::Kind::File) return nullptr;
        return &(blocks_[line] = {.first = line, .last = line, .column = alone.column, .image = true, .source = link::PathOf(folder_, target)});
    }
    const markdown::CodeBlock found = markdown::FindCodeBlock(source, static_cast<int>(line));
    if (found.first < 0) return nullptr;
    Block block{.first = found.first, .last = found.last, .column = found.column};
    if (found.closed && found.language == "mermaid" && found.text.find_first_not_of(" \t\r\n") != std::string::npos)
        block.source = link::Wide(found.text, codepage);
    return &(blocks_[found.first] = std::move(block));
}

int Overlay::SourceLeft(const Block& block, Sci_Position line) const {
    if (block.image) return block.column ? std::max(clipLeft_, static_cast<int>(Sci(SCI_POINTXFROMPOSITION, 0, Sci(SCI_POSITIONFROMLINE, static_cast<uptr_t>(line)) + block.column))) : clipLeft_;
    const Sci_Position begin = Sci(SCI_POSITIONFROMLINE, static_cast<uptr_t>(line)), end = Sci(SCI_GETLINEENDPOSITION, static_cast<uptr_t>(line));
    Sci_Position at = begin;
    for (; at < end; ++at) {
        const auto style = static_cast<int>(Sci(SCI_GETSTYLEAT, static_cast<uptr_t>(at)) & 0xFF);
        if (style >= markdown::Code && style <= markdown::CodeLang) break;
    }
    return at == begin ? clipLeft_ : std::max(clipLeft_, static_cast<int>(Sci(SCI_POINTXFROMPOSITION, 0, at)));
}

Overlay::Sized Overlay::Measure(const Block& block, bool draw) {
    Sized sized;
    const auto back = static_cast<COLORREF>(Sci(SCI_STYLEGETBACK, STYLE_DEFAULT));
    const int points = std::max(1, static_cast<int>(Sci(SCI_STYLEGETSIZE, STYLE_DEFAULT)));
    const int indent = static_cast<int>(Sci(SCI_POINTXFROMPOSITION, 0, Sci(SCI_POSITIONFROMLINE, block.first) + block.column) + Sci(SCI_GETXOFFSET));
    sized.room = std::max(pad_ * 8, static_cast<int>(size_.cx) - indent - pad_);
    picture::Look look;
    if (!block.image) {
        look.dark = GetRValue(back) * 299 + GetGValue(back) * 587 + GetBValue(back) * 114 < 128000;
        look.back = back;
    }
    look.percent = std::clamp(MulDiv(dpi_ * 100 / 96, points + zoom_, points), 40, 400);
    look.width = sized.room;
    const std::wstring source = block.image ? image::Source(block.source) : block.source;
    const picture::Result made = source.empty() ? picture::Result{picture::State::Failed, nullptr}
                                                : (block.image ? image::g_images : mermaid::g_diagrams).Find(source, look, draw);
    sized.known = made.state != picture::State::Unknown;
    if (made.state != picture::State::Ready) return sized;
    sized.picture = made.picture;
    for (Sci_Position l = block.first; l <= block.last; ++l) sized.rows += static_cast<int>(Sci(SCI_WRAPCOUNT, static_cast<uptr_t>(l)));
    const float scale = std::min(1.f, static_cast<float>(sized.room) / static_cast<float>(sized.picture->width));
    const int height = static_cast<int>(static_cast<float>(sized.picture->height) * scale) + 2 * pad_;
    // An image stays below its source while that is shown, so it needs all of its height there.
    sized.space = std::max(0, (height + lineHeight_ - 1) / lineHeight_ - (block.image ? 0 : sized.rows));
    return sized;
}

int Overlay::SpaceBelow(Sci_Position line) {
    if (!active_ || !size_.cx) return -1;
    const Block* block = FindBlock(line);
    if (!block || line != block->last || block->source.empty()) return 0;
    const Sized sized = Measure(*block, false);
    return sized.known ? sized.space : -1;
}

Sci_Position Overlay::LayoutPicture(Sci_Position line) {
    Block* block = FindBlock(line);
    if (!block) return -1;
    // While the caret is in the block, its source is shown.
    const bool shown = IsSource(block->first, block->last);
    if (block->source.empty() || (shown && !block->image)) return block->last;
    for (Sci_Position l = block->first; l <= block->last; ++l)
        if (!Sci(SCI_GETLINEVISIBLE, static_cast<uptr_t>(l))) return block->last;
    const Sized sized = Measure(*block, true);
    if (!sized.picture) return block->last;
    const int space = Sci(SCI_ANNOTATIONGETVISIBLE) ? space::Rows(fn_, ptr_, block->last) : 0;
    if (space != sized.space && block->asked != sized.space) {
        // Make the space first. If that is not possible, such as in the other view of the document, the diagram is made to fit.
        block->asked = sized.space;
        if (!IsMouseBusy()) settling_ = SetTimer(editor_, kSettleTimer, USER_TIMER_MINIMUM, nullptr) != 0;
        return block->last;
    }
    DrawnPicture drawn;
    drawn.first = block->first;
    drawn.last = block->last;
    drawn.picture = sized.picture;
    const Sci_Position start = Sci(SCI_POSITIONFROMLINE, static_cast<uptr_t>(block->first));
    drawn.top = static_cast<int>(Sci(SCI_POINTYFROMPOSITION, 0, start));
    drawn.bottom = drawn.top + (sized.rows + std::max(0, space)) * lineHeight_;
    if (block->image) drawn.image = start + block->column;
    if (shown) drawn.top += sized.rows * lineHeight_;
    if (drawn.bottom <= drawn.top) return block->last;
    const auto width = static_cast<float>(sized.picture->width), height = static_cast<float>(sized.picture->height);
    const float scale = std::min({1.f, static_cast<float>(sized.room) / width, static_cast<float>(drawn.bottom - drawn.top) / height});
    drawn.left = static_cast<int>(Sci(SCI_POINTXFROMPOSITION, 0, start + block->column));
    drawn.width = static_cast<int>(width * scale);
    drawn.height = static_cast<int>(height * scale);
    // The marks of a quote or list to the left stay visible.
    int y = drawn.top;
    for (Sci_Position l = block->first; l <= block->last && !shown; ++l) {
        drawn.covers.push_back({y, y + lineHeight_, SourceLeft(*block, l)});
        const int next = y + lineHeight_ * static_cast<int>(Sci(SCI_WRAPCOUNT, static_cast<uptr_t>(l)));
        drawn.covers.push_back({y + lineHeight_, next, clipLeft_});
        y = next;
    }
    drawn.covers.push_back({y, drawn.bottom, clipLeft_});
    pictures_.push_back(std::move(drawn));
    return block->last;
}

void Overlay::DrawPicture(const DrawnPicture& p) {
    Fill(static_cast<float>(clipLeft_), static_cast<float>(p.top), static_cast<float>(size_.cx), static_cast<float>(p.bottom),
         static_cast<COLORREF>(Sci(SCI_STYLEGETBACK, STYLE_DEFAULT)));
    auto& bitmap = bitmaps_[p.picture];
    if (!bitmap) {
        const D2D1_SIZE_U size{static_cast<UINT32>(p.picture->width), static_cast<UINT32>(p.picture->height)};
        const auto props = D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED));
        if (FAILED(target_->CreateBitmap(size, p.picture->pixels.data(), size.width * sizeof(DWORD), props, &bitmap))) return;
    }
    const auto left = static_cast<float>(p.left), top = static_cast<float>(p.top + std::max(0, std::min(pad_, (p.bottom - p.top - p.height) / 2)));
    target_->PushAxisAlignedClip(D2D1::RectF(static_cast<float>(clipLeft_), static_cast<float>(p.top), static_cast<float>(size_.cx),
                                             static_cast<float>(p.bottom)), D2D1_ANTIALIAS_MODE_ALIASED);
    target_->DrawBitmap(bitmap.Get(), D2D1::RectF(left, top, left + static_cast<float>(p.width), top + static_cast<float>(p.height)), 1,
                        p.width == p.picture->width ? D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR : D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
    target_->PopAxisAlignedClip();
}

// A click leads to the line of code below the pointer, or to the image.
bool Overlay::HitPicture(POINT pt, Sci_Position& pos, Sci_Position& on) const {
    for (const DrawnPicture& p : pictures_) {
        const auto cover = std::find_if(p.covers.begin(), p.covers.end(), [&](const Cover& c) { return pt.y >= c.top && pt.y < c.bottom; });
        if (cover == p.covers.end()) continue;
        if (pt.x < cover->left) return false;
        pos = std::clamp<Sci_Position>(Sci(SCI_POSITIONFROMPOINT, static_cast<uptr_t>(pt.x), pt.y), Sci(SCI_POSITIONFROMLINE, static_cast<uptr_t>(p.first)),
                                       Sci(SCI_GETLINEENDPOSITION, static_cast<uptr_t>(p.last)));
        on = -1;
        if (p.image < 0) return true;
        pos = p.image;
        if (pt.x >= p.left && pt.x < p.left + p.width) on = p.image;
        return true;
    }
    return false;
}

}  // namespace overlay
