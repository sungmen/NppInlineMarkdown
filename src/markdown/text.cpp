// SPDX-License-Identifier: GPL-3.0-or-later
#include "markdown/text.h"

#include <algorithm>
#include <vector>

#include "common/ascii.h"
#include "markdown/entity.h"
#include "markdown/html.h"
#include "markdown/link.h"

namespace markdown::text {

using common::ascii::IsPunct, common::ascii::IsWhite;

namespace {

using common::ascii::IsAlnum, common::ascii::IsLetter;

enum class Kind { Space, Punct, Other };

// Kind of the character starting at p, for deciding whether a mark can open or close emphasis
Kind KindAt(std::string_view s) {
    if (s.empty() || IsWhite(s[0])) return Kind::Space;
    const auto at = [&](Pos i) { return i < s.size() ? static_cast<unsigned char>(s[i]) : 0; };
    if (at(0) < 0x80) return IsPunct(s[0]) ? Kind::Punct : Kind::Other;
    if (at(0) == 0xC2) {
        if (at(1) == 0xA0) return Kind::Space;
        return std::string_view("\xA1\xA7\xAB\xB6\xB7\xBB\xBF").find(s.substr(1, 1)) != npos ? Kind::Punct : Kind::Other;
    }
    const int last = at(0) << 16 | at(1) << 8 | at(2);
    const auto in = [&](int from, int to) { return last >= from && last <= to; };
    if (last == 0xE38080 || in(0xE28080, 0xE2808A)) return Kind::Space;
    // General punctuation, CJK punctuation and full-width ASCII punctuation
    const bool punct = in(0xE28090, 0xE280A7) || in(0xE280B0, 0xE2819E) || in(0xE38081, 0xE38083) || in(0xE38088, 0xE38091) ||
                       in(0xE38094, 0xE3809F) || in(0xEFBC81, 0xEFBC8F) || in(0xEFBC9A, 0xEFBCA0) || in(0xEFBCBB, 0xEFBCBF) ||
                       in(0xEFBD9B, 0xEFBDA5);
    return punct ? Kind::Punct : Kind::Other;
}

Kind KindBefore(std::string_view s, Pos b, Pos p) {
    if (p == b) return Kind::Space;
    Pos q = p - 1;
    while (q > b && p - q < 4 && (static_cast<unsigned char>(s[q]) & 0xC0) == 0x80) --q;
    return KindAt(s.substr(q, p - q));
}

// End of an autolink such as <https://a.b> or <a@b.c>, or npos
Pos AutolinkEnd(std::string_view s, Pos p, Pos e) {
    const Pos end = s.find('>', p);
    if (end == npos || end >= e) return npos;
    const auto body = s.substr(p + 1, end - p - 1);
    if (body.empty() || body.find_first_of(" \t\n<") != npos) return npos;
    Pos n = 0;
    while (n < body.size() && (IsAlnum(body[n]) || body[n] == '+' || body[n] == '.' || body[n] == '-')) ++n;
    if (n >= 2 && n <= 32 && n < body.size() && body[n] == ':' && IsLetter(body[0])) return end + 1;
    const Pos at = body.find('@');
    if (at == npos || at == 0 || at + 1 == body.size()) return npos;
    const auto user = body.substr(0, at), host = body.substr(at + 1);
    const bool good = std::all_of(user.begin(), user.end(), [](char c) { return IsAlnum(c) || std::string_view(".!#$%&'*+/=?^_`{|}~-").find(c) != npos; }) &&
                      std::all_of(host.begin(), host.end(), [](char c) { return IsAlnum(c) || c == '-' || c == '.'; }) &&
                      IsAlnum(host.front()) && IsAlnum(host.back()) && host.find("..") == npos;
    return good ? end + 1 : npos;
}

// End of the email address around the '@' at p, or npos. It is looked for between b and e, and begin receives its start.
Pos EmailEnd(std::string_view s, Pos b, Pos p, Pos e, Pos& begin) {
    const auto in = [](char c, std::string_view others) { return IsAlnum(c) || others.find(c) != npos; };
    begin = p;
    while (begin > b && in(s[begin - 1], ".+-_")) --begin;
    if (begin == p) return npos;
    Pos end = p + 1;
    bool dot = false;
    for (; end < e; ++end) {
        if (s[end] == '.' && end > p + 1 && end + 1 < e && IsAlnum(s[end + 1])) dot = true;
        else if (!in(s[end], "-_")) break;
    }
    // Like GitHub, do not accept a digit at the end or another '@' after it.
    if (!dot || !IsLetter(s[end - 1]) || (end < e && s[end] == '@')) return npos;
    const auto before = s.substr(b, begin - b);
    for (const std::string_view scheme : {"mailto:", "xmpp:"}) {
        if (!before.ends_with(scheme) || (before.size() > scheme.size() && IsAlnum(before[before.size() - scheme.size() - 1]))) continue;
        begin -= scheme.size();
        if (scheme != "xmpp:" || end + 1 >= e || s[end] != '/' || !in(s[end + 1], "@.")) continue;
        for (++end; end < e && in(s[end], "@."); ++end) {}
        while (s[end - 1] == '.') --end;
    }
    return end;
}

// End of an address written without marks, or npos
Pos UrlEnd(std::string_view s, Pos b, Pos p, Pos e) {
    const auto rest = s.substr(p, e - p);
    const bool www = rest.starts_with("www.");
    if (p > b && (www ? !IsWhite(s[p - 1]) && std::string_view("*_~(").find(s[p - 1]) == npos : IsLetter(s[p - 1]))) return npos;
    const Pos host = www ? 0 : rest.starts_with("http://") ? 7 : rest.starts_with("https://") ? 8 : npos;
    if (host == npos || host >= rest.size() || !(IsAlnum(rest[host]) || static_cast<unsigned char>(rest[host]) >= 0x80)) return npos;
    // The last two parts of the domain name cannot contain '_'.
    int parts[2] = {};
    for (Pos q = www ? 0 : host; q < rest.size(); ++q) {
        if (rest[q] == '\\' && q + 1 < rest.size()) ++q;
        if (rest[q] == '_') ++parts[1];
        else if (rest[q] == '.') parts[0] = parts[1], parts[1] = 0;
        else if (rest[q] != '-' && KindAt(rest.substr(q)) != Kind::Other) break;
    }
    if (parts[0] || parts[1]) return npos;
    Pos n = std::min(rest.find_first_of(" \t\n<"), rest.size());
    for (bool more = true; more && n > host;) {
        const char c = rest[n - 1];
        more = std::string_view("?!.,:*_~'\"").find(c) != npos;
        if (c == ')') {
            const auto url = rest.substr(0, n);
            more = std::count(url.begin(), url.end(), ')') > std::count(url.begin(), url.end(), '(');
        } else if (c == ';') {
            Pos amp = n - 1;
            while (amp > host && IsAlnum(rest[amp - 1])) --amp;
            if (amp > host && amp < n - 1 && rest[amp - 1] == '&') {
                n = amp - 1;
                more = true;
                continue;
            }
        }
        if (more) --n;
    }
    return n <= host || (www && n <= 4) ? npos : p + n;
}

}  // namespace

// End of the code span starting at p, or npos
Pos Line::CodeEnd(Pos p, Pos e) const {
    const Pos n = RunLength(p, e);
    for (Pos q = p + n; q < e;) {
        if (s_[q] != '`') { ++q; continue; }
        const Pos length = RunLength(q, e);
        q += length;
        if (length == n) return q;
    }
    return npos;
}

// A run of '*', '_' or '~' that can open or close emphasis
struct Line::Run {
    Pos at = 0, length = 0, total = 0;
    char c = 0;
    bool open = false, close = false;
    int prev = -1, next = -1;

    // Whether this run can open what the other one closes
    bool Matches(const Run& closer) const {
        if (c != closer.c || !open) return false;
        return !((close || closer.open) && (total + closer.total) % 3 == 0 && (total % 3 != 0 || closer.total % 3 != 0));
    }
};

enum EmphasisKind { StrongKind, WeakKind, StrikeKind };

// See "An algorithm for parsing nested emphasis and links" in CommonMark.
template <class Matched> void Line::Emphasis(std::vector<Run>& runs, int rawMark, Matched matched) {
    const int count = static_cast<int>(runs.size());
    for (int i = 0; i < count; ++i) {
        runs[static_cast<size_t>(i)].prev = i - 1;
        runs[static_cast<size_t>(i)].next = i + 1 < count ? i + 1 : -1;
    }
    const auto unlink = [&](int i) {
        const Run& r = runs[static_cast<size_t>(i)];
        if (r.prev >= 0) runs[static_cast<size_t>(r.prev)].next = r.next;
        if (r.next >= 0) runs[static_cast<size_t>(r.next)].prev = r.prev;
    };
    int bottom[18];  // no opener is left at or before these runs
    std::fill(std::begin(bottom), std::end(bottom), -1);
    for (int i = runs.empty() ? -1 : 0; i >= 0;) {
        Run& closer = runs[static_cast<size_t>(i)];
        if (!closer.close) {
            i = closer.next;
            continue;
        }
        int& stop = bottom[(closer.c == '*' ? 0 : closer.c == '_' ? 6 : 12) + (closer.open ? 3 : 0) + static_cast<int>(closer.total % 3)];
        int o = closer.prev;
        while (o > stop && !runs[static_cast<size_t>(o)].Matches(closer)) o = runs[static_cast<size_t>(o)].prev;
        if (o <= stop || o < 0) {
            stop = closer.prev;
            const int next = closer.next;
            if (!closer.open) unlink(i);
            i = next;
            continue;
        }
        Run& opener = runs[static_cast<size_t>(o)];
        closer.prev = o;
        opener.next = i;
        if (closer.c == '~' && opener.length != closer.length) {
            // Like GitHub, '~' and '~~' cancel each other out.
            const int next = closer.next;
            unlink(i);
            unlink(o);
            i = next;
            continue;
        }
        const Pos n = closer.c == '~' ? closer.length : opener.length >= 2 && closer.length >= 2 ? 2 : 1;
        opener.length -= n;
        const Pos from = opener.at + opener.length;
        // Marks next to each other, as in ***text***, appear together.
        const bool shown = Shows(opener.at, closer.at + closer.length);
        Mark(from, from + n, Hidden, shown, rawMark);
        Mark(closer.at, closer.at + n, Hidden, shown, rawMark);
        matched(from, from + n, closer.at, closer.at + n, closer.c == '~' ? StrikeKind : n == 2 ? StrongKind : WeakKind);
        closer.at += n;
        closer.length -= n;
        if (opener.length == 0) unlink(o);
        if (closer.length == 0) {
            const int next = closer.next;
            unlink(i);
            i = next;
        }
    }
}

Pos Line::LinkEnd(Pos text, Pos close, Pos e, std::string_view& address) const {
    const auto s = s_.substr(0, e);
    if (const Pos end = link::TargetEnd(s, close + 1, address); end != npos) return end;
    if (references_.empty()) return npos;
    // [text][label], [label][] or [label]
    auto label = s.substr(text, close - text);
    Pos end = close + 1;
    if (const Pos labelEnd = link::LabelEnd(s, close + 1); labelEnd != npos) {
        const auto second = s.substr(close + 2, labelEnd - close - 3);
        // Brackets with only spaces are not a label.
        if (second.empty() || second.find_first_not_of(" \t\n") != npos) end = labelEnd;
        if (!second.empty() && end == labelEnd) label = second;
    }
    if (label.size() > link::kMaxLabel) return npos;
    const auto found = references_.find(link::NormalizeLabel(label));
    if (found == references_.end()) return npos;
    address = found->second;
    return end;
}

const Footnote* Line::FootnoteAt(Pos p, Pos close) const {
    if (references_.footnotes.empty() || s_[p + 1] != '^' || close == p + 2) return nullptr;
    const auto label = s_.substr(p + 2, close - p - 2);
    if (label.find_first_of(" \t\n") != npos) return nullptr;
    const auto found = references_.footnotes.find(link::NormalizeLabel(label));
    return found == references_.footnotes.end() ? nullptr : &found->second;
}

// Styles the inline syntax from b to e. Each kind of mark has a function that styles what starts at p and returns where to go on.
class Line::Inliner {
public:
    Inliner(Line& line, Pos b, Pos e, int fixed) : line_(line), s_(line.s_), b_(b), e_(e), fixed_(fixed), rawMark_(fixed >= 0 ? fixed : Dim), done_(e - b) {}

    // Returns whether there is something that GitHub does not allow in math.
    bool Style() {
        line_.Fill(b_, e_, Inner(Text));
        for (Pos p = b_; p < e_;) p = At(p);
        StyleEmphasis();
        if (fixed_ < 0) StyleAddresses();
        ReplaceTexts();
        return other_;
    }

private:
    struct Bracket {
        Pos at, text;  // the '[' or '![', and the position after it
        size_t runs;   // number of runs before it
        bool active;
    };
    // Something shown as other text: a character reference, or the label of a footnote
    struct Replaced {
        Pos at, end;
        std::string glyph;
    };

    int Inner(int style) const { return fixed_ >= 0 ? fixed_ : style; }
    // Emphasis does not restyle these bytes.
    void Finish(Pos from, Pos to) {
        std::fill(done_.begin() + static_cast<ptrdiff_t>(from - b_), done_.begin() + static_cast<ptrdiff_t>(to - b_), '\1');
    }
    bool IsDone(Pos p) const { return done_[p - b_] != 0; }

    Pos At(Pos p) {
        switch (const char c = s_[p]) {
        case '\\': return Escape(p);
        case '`': return CodeSpan(p);
        case '<': return Angle(p);
        case '&': return CharacterReference(p);
        case '@': addresses_.push_back(p); return p + 1;
        case '!':
        case '[': return OpenBracket(p);
        case ']': return CloseBracket(p);
        case '*':
        case '_':
        case '~': return EmphasisMark(p);
        case 'h':
        case 'w': return WebAddress(p, c == 'w' ? "http://" : "");
        default: return p + 1;
        }
    }

    Pos Escape(Pos p) {
        if (p + 1 >= e_ || !(IsPunct(s_[p + 1]) || s_[p + 1] == '\n')) return p + 1;
        line_.Mark(p, p + 1, Hidden, line_.Shows(p, s_[p + 1] == '\n' ? p + 1 : p + 2), rawMark_);
        Finish(p, p + 1);
        return p + 2;
    }

    Pos CodeSpan(Pos p) {
        const Pos n = line_.RunLength(p, e_), end = n == unclosedCode_ ? npos : line_.CodeEnd(p, e_);
        if (end == npos) {
            unclosedCode_ = n;
            return p + n;
        }
        Pos from = p + n, to = end - n;
        const auto code = s_.substr(from, to - from);
        const bool padded = code.size() > 2 && IsWhite(code.front()) && IsWhite(code.back()) && code.front() != '\t' &&
                            code.back() != '\t' && code.find_first_not_of(" \n") != npos;
        if (padded) ++from, --to;
        const bool shown = line_.Shows(p, end);
        line_.Mark(p, from, Hidden, shown, rawMark_);
        line_.Fill(from, to, Inner(InlineCode));
        line_.Mark(to, end, Hidden, shown, rawMark_);
        Finish(p, end);
        other_ = true;
        return end;
    }

    // An autolink or an HTML tag
    Pos Angle(Pos p) {
        if (const Pos end = AutolinkEnd(s_, p, e_); end != npos) {
            const bool shown = line_.Shows(p, end);
            line_.Mark(p, p + 1, Hidden, shown, rawMark_);
            line_.Fill(p + 1, end - 1, Inner(Link));
            line_.Mark(end - 1, end, Hidden, shown, rawMark_);
            Finish(p, end);
            const auto address = s_.substr(p + 1, end - p - 2);
            line_.AddLink(p, end, address, address.find(':') == npos ? "mailto:" : "");
            other_ = true;
            return end;
        }
        const Pos end = TagEnd(p);
        if (end == npos) return p + 1;
        line_.Fill(p, end, Inner(Dim));
        Finish(p, end);
        other_ |= s_[p + 1] == '/';
        return end;
    }

    // End of the tag, comment or the like at p, or npos
    Pos TagEnd(Pos p) {
        const auto closer = html::Closer(s_.substr(p, e_ - p));
        if (closer.empty()) return html::TagEnd(s_.substr(0, e_), p);
        if (std::find(unclosed_.begin(), unclosed_.end(), closer) != unclosed_.end()) return npos;
        const Pos end = s_.substr(0, e_).find(closer, p + 2);
        if (end != npos) return end + closer.size();
        unclosed_.push_back(closer);
        return npos;
    }

    Pos CharacterReference(Pos p) {
        std::string glyph;
        const Pos end = entity::EntityEnd(s_, p, e_, line_.references_.unicode, glyph);
        if (end == npos || line_.Shows(p, end)) return p + 1;
        replaced_.push_back({p, end, std::move(glyph)});
        return end;
    }

    // The start of a link, image or footnote
    Pos OpenBracket(Pos p) {
        if (s_[p] == '!' && (p + 1 >= e_ || s_[p + 1] != '[')) return p + 1;
        const Pos text = p + (s_[p] == '!' ? 2 : 1);
        brackets_.push_back({p, text, runs_.size(), true});
        return text;
    }

    Pos CloseBracket(Pos p) {
        if (brackets_.empty()) return p + 1;
        const Bracket open = brackets_.back();
        brackets_.pop_back();
        if (!open.active) return p + 1;
        std::string_view address;
        if (const Pos end = line_.LinkEnd(open.text, p, e_, address); end != npos) {
            StyleLink(open, p, end, address);
            return end;
        }
        if (const Footnote* note = line_.FootnoteAt(open.text - 1, p)) {
            runs_.resize(open.runs);  // there is no emphasis in a label
            StyleFootnote(open.text - 1, p, note->number);
        }
        return p + 1;
    }

    // A link or image whose text ends with the ']' at close
    void StyleLink(const Bracket& open, Pos close, Pos end, std::string_view address) {
        const bool image = s_[open.at] == '!';
        // Emphasis inside a link is separate from emphasis outside.
        std::vector<Line::Run> inside(runs_.begin() + static_cast<ptrdiff_t>(open.runs), runs_.end());
        runs_.resize(open.runs);
        line_.Emphasis(inside, rawMark_, [](Pos, Pos, Pos, Pos, int) {});
        for (Pos q = open.text; q < close; ++q) {
            const int style = static_cast<unsigned char>(line_.out_[q]);
            line_.Fill(q, q + 1, style == Hidden || style == LinkIcon || style == ImageIcon ? Hidden : Inner(Link));
        }
        const bool shown = line_.Shows(open.at, end);
        line_.Mark(open.at, open.text, image && fixed_ < 0 ? ImageIcon : Hidden, shown, rawMark_);
        // Put the icon only on the single ']'. It would be drawn several times if Notepad++'s URL marking split the range.
        line_.Mark(close, close + 1, image || fixed_ >= 0 ? Hidden : LinkIcon, shown, rawMark_);
        line_.Mark(close + 1, end, Hidden, shown, rawMark_);
        Finish(open.at, end);
        line_.AddLink(open.at, end, address);
        if (image) return;
        other_ = true;
        // A link cannot contain another link; the inner one wins.
        for (auto it = brackets_.rbegin(); it != brackets_.rend(); ++it) {
            if (s_[it->at] == '!') continue;
            if (!it->active) break;
            it->active = false;
        }
    }

    // A footnote from the '[' at at to the ']' at close, shown as its number
    void StyleFootnote(Pos at, Pos close, int number) {
        const auto label = s_.substr(at + 2, close - at - 2);
        const std::string shown = std::to_string(number);
        line_.Fill(at, close + 1, Inner(Link));
        if (line_.Shows(at, close + 1)) {
            line_.Fill(at, at + 2, rawMark_);
            line_.Fill(close, close + 1, rawMark_);
        } else if (label == shown) {
            line_.Fill(at + 1, at + 2, Hidden);
        } else if (number) {
            replaced_.push_back({at, close + 1, "[" + shown + "]"});
        }
        Finish(at, close + 1);
        if (line_.links_) line_.links_->push_back({at, close + 1, std::string(label), link::LinkSpan::FootnoteReference});
        other_ = true;
    }

    Pos EmphasisMark(Pos p) {
        const char c = s_[p];
        const Pos n = line_.RunLength(p, e_);
        // Like GitHub, look past any '~' next to the run.
        Pos from = p, to = p + n;
        while (from > b_ && s_[from - 1] == '~') --from;
        while (to < e_ && s_[to] == '~') ++to;
        const Kind before = KindBefore(s_, b_, from), after = KindAt(s_.substr(to, e_ - to));
        using enum Kind;
        const bool left = after != Space && (after != Punct || before != Other);
        const bool right = before != Space && (before != Punct || after != Other);
        Line::Run run{p, n, n, c, left, right};
        if (c == '_') {
            run.open = left && (!right || before == Punct);
            run.close = right && (!left || after == Punct);
        }
        if ((run.open || run.close) && (c != '~' || n <= 2)) runs_.push_back(run);
        return p + n;
    }

    // An address written without marks. scheme: what it lacks if it starts with www.
    Pos WebAddress(Pos p, const char* scheme) {
        const Pos end = UrlEnd(s_, b_, p, e_);
        const bool later = end != npos ? !brackets_.empty() : s_.substr(p, 4) == "http" || s_.substr(p, 4) == "www.";
        if (later) addresses_.push_back(p);
        if (end == npos || !brackets_.empty()) return p + 1;
        line_.Fill(p, end, Inner(Link));
        Finish(p, end);
        line_.AddLink(p, end, s_.substr(p, end - p), scheme);
        other_ = true;
        return end;
    }

    // Styles the text between the marks of emphasis that belong together.
    void StyleEmphasis() {
        if (runs_.empty()) return;
        std::vector<int> change[3];  // how many pairs of each kind start or end at each byte
        for (auto& v : change) v.assign(e_ - b_ + 1, 0);
        line_.Emphasis(runs_, rawMark_, [&](Pos open, Pos begin, Pos end, Pos close, int kind) {
            Finish(open, begin);
            Finish(end, close);
            ++change[kind][begin - b_];
            --change[kind][end - b_];
        });
        if (fixed_ >= 0) return;
        int open[3] = {};
        for (Pos p = b_; p < e_; ++p) {
            for (int k = 0; k < 3; ++k) open[k] += change[k][p - b_];
            if (IsDone(p)) continue;
            line_.Fill(p, p + 1, open[StrikeKind] ? Strike : open[StrongKind] ? (open[WeakKind] ? BoldItalic : Bold) : open[WeakKind] ? Italic : Text);
        }
    }

    // Styles the web and email addresses that could be told only when the brackets and emphasis around them were known.
    void StyleAddresses() {
        Pos last = b_;
        for (const Pos p : addresses_) {
            if (p < last || IsDone(p)) continue;
            Pos begin = p, end = p;
            while (end < e_ && !IsDone(end)) ++end;
            if (s_[p] == '@') {
                while (begin > last && !IsDone(begin - 1)) --begin;
                end = EmailEnd(s_, begin, p, end, begin);
            } else {
                end = UrlEnd(s_, b_, p, end);
            }
            if (end == npos) continue;
            line_.Fill(begin, end, Link);
            const auto address = s_.substr(begin, end - begin);
            line_.AddLink(begin, end, address, s_[p] == 'w' ? "http://" : s_[p] == '@' && address.find(':') == npos ? "mailto:" : "");
            other_ = true;
            last = end;
        }
    }

    // The text around a character reference has its style only after everything else is styled.
    void ReplaceTexts() {
        for (const Replaced& x : replaced_) {
            const int style = entity::EntityStyle(static_cast<unsigned char>(line_.out_[x.at]), x.glyph);
            if (!style) continue;
            line_.Fill(x.at, x.at + 1, style);
            line_.Fill(x.at + 1, x.end, Hidden);
        }
    }

    Line& line_;
    std::string_view s_;
    Pos b_, e_;
    int fixed_, rawMark_;
    bool other_ = false;
    std::vector<char> done_;
    std::vector<Bracket> brackets_;
    std::vector<Line::Run> runs_;
    // What may be a web address (after a '[' that may not be a link, or before a closing '_') or the '@' of an email address
    std::vector<Pos> addresses_;
    std::vector<Replaced> replaced_;
    std::vector<std::string_view> unclosed_;  // closing marks of comments and the like known not to follow
    Pos unclosedCode_ = 0;                    // length of a run of '`' known to have no closing run
};

bool Line::Inline(Pos b, Pos e, int fixed) { return b < e && Inliner(*this, b, e, fixed).Style(); }

void StyleInline(std::string_view text, std::string& styles, const References& references, bool source) {
    styles.assign(text.size(), static_cast<char>(Text));
    Line(text, source, styles, references).Inline(0, text.size());
}

}  // namespace markdown::text
