// SPDX-License-Identifier: GPL-3.0-or-later
// Inline syntax of CommonMark and GFM: emphasis, strikethrough, inline code, links, images, autolinks, HTML tags
#include <algorithm>
#include <cctype>
#include <vector>

#include "html.h"
#include "markdown_internal.h"

namespace markdown {
namespace text {

bool IsAlnum(char c) {
    const auto u = static_cast<unsigned char>(c);
    return u < 0x80 && std::isalnum(u);
}
bool IsLetter(char c) { return IsAlnum(c) && !(c >= '0' && c <= '9'); }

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

}  // namespace text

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
        const auto matches = [&](const Run& o) {
            if (o.c != closer.c || !o.open) return false;
            return !((o.close || closer.open) && (o.total + closer.total) % 3 == 0 && (o.total % 3 != 0 || closer.total % 3 != 0));
        };
        int o = closer.prev;
        while (o > stop && !matches(runs[static_cast<size_t>(o)])) o = runs[static_cast<size_t>(o)].prev;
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
    if (const Pos end = TargetEnd(s, close + 1, address); end != npos) return end;
    if (references_.empty()) return npos;
    // [text][label], [label][] or [label]
    auto label = s.substr(text, close - text);
    Pos end = close + 1;
    if (const Pos labelEnd = LabelEnd(s, close + 1); labelEnd != npos) {
        const auto second = s.substr(close + 2, labelEnd - close - 3);
        // Brackets with only spaces are not a label.
        if (second.empty() || second.find_first_not_of(" \t\n") != npos) end = labelEnd;
        if (!second.empty() && end == labelEnd) label = second;
    }
    if (label.size() > kMaxLabel) return npos;
    const auto found = references_.find(NormalizeLabel(label));
    if (found == references_.end()) return npos;
    address = found->second;
    return end;
}

const Footnote* Line::FootnoteAt(Pos p, Pos close) const {
    if (references_.footnotes.empty() || s_[p + 1] != '^' || close == p + 2) return nullptr;
    const auto label = s_.substr(p + 2, close - p - 2);
    if (label.find_first_of(" \t\n") != npos) return nullptr;
    const auto found = references_.footnotes.find(NormalizeLabel(label));
    return found == references_.footnotes.end() ? nullptr : &found->second;
}

bool Line::Inline(Pos b, Pos e, int fixed) {
    const int rawMark = fixed >= 0 ? fixed : Dim;
    const auto inner = [&](int style) { return fixed >= 0 ? fixed : style; };
    if (b >= e) return false;
    Fill(b, e, inner(Text));

    struct Bracket {
        Pos at, text;  // the '[' or '![', and the position after it
        size_t runs;   // number of runs before it
        bool active;
    };
    bool other = false;  // whether there is something that GitHub does not allow in math
    std::vector<Bracket> brackets;
    std::vector<Run> runs;
    std::vector<Pos> addresses;  // what may be a web address (after a '[' that may not be a link, or before a closing '_') or the '@' of an email address
    struct Reference {
        Pos at, end;
        std::string glyph;
    };
    std::vector<Reference> entities;
    // They are shown as other text, as are the labels of footnotes. The text around a character reference has its style only after everything else is styled.
    const auto replaceEntities = [&] {
        for (const Reference& x : entities) {
            const int style = EntityStyle(static_cast<unsigned char>(out_[x.at]), x.glyph);
            if (!style) continue;
            Fill(x.at, x.at + 1, style);
            Fill(x.at + 1, x.end, Hidden);
        }
    };
    std::vector<std::string_view> unclosed;  // closing marks of comments and the like known not to follow
    std::vector<char> done(e - b);  // bytes that emphasis does not restyle
    const auto finish = [&](Pos from, Pos to) { std::fill(done.begin() + static_cast<ptrdiff_t>(from - b), done.begin() + static_cast<ptrdiff_t>(to - b), '\1'); };
    Pos unclosedCode = 0;  // length of a run of '`' known to have no closing run
    for (Pos p = b; p < e;) {
        const char c = s_[p];
        if (c == '\\' && p + 1 < e && (IsPunct(s_[p + 1]) || s_[p + 1] == '\n')) {
            Mark(p, p + 1, Hidden, Shows(p, s_[p + 1] == '\n' ? p + 1 : p + 2), rawMark);
            finish(p, p + 1);
            p += 2;
        } else if (c == '`') {
            const Pos n = RunLength(p, e);
            const Pos end = n == unclosedCode ? npos : CodeEnd(p, e);
            if (end == npos) {
                unclosedCode = n;
                p += n;
                continue;
            }
            Pos from = p + n, to = end - n;
            const auto code = s_.substr(from, to - from);
            const bool padded = code.size() > 2 && IsWhite(code.front()) && IsWhite(code.back()) && code.front() != '\t' &&
                                code.back() != '\t' && code.find_first_not_of(" \n") != npos;
            if (padded) ++from, --to;
            const bool shown = Shows(p, end);
            Mark(p, from, Hidden, shown, rawMark);
            Fill(from, to, inner(InlineCode));
            Mark(to, end, Hidden, shown, rawMark);
            finish(p, end);
            other = true;
            p = end;
        } else if (c == '<') {
            if (const Pos link = text::AutolinkEnd(s_, p, e); link != npos) {
                const bool shown = Shows(p, link);
                Mark(p, p + 1, Hidden, shown, rawMark);
                Fill(p + 1, link - 1, inner(Link));
                Mark(link - 1, link, Hidden, shown, rawMark);
                finish(p, link);
                const auto address = s_.substr(p + 1, link - p - 2);
                AddLink(p, link, address, address.find(':') == npos ? "mailto:" : "");
                other = true;
                p = link;
            } else {
                Pos tag = npos;
                const auto closer = html::Closer(s_.substr(p, e - p));
                if (closer.empty()) {
                    tag = html::TagEnd(s_.substr(0, e), p);
                } else if (std::find(unclosed.begin(), unclosed.end(), closer) == unclosed.end()) {
                    tag = s_.substr(0, e).find(closer, p + 2);
                    if (tag == npos) unclosed.push_back(closer);
                    else tag += closer.size();
                }
                if (tag == npos) {
                    ++p;
                    continue;
                }
                Fill(p, tag, inner(Dim));
                finish(p, tag);
                other |= s_[p + 1] == '/';
                p = tag;
            }
        } else if (c == '&') {
            std::string glyph;
            const Pos end = EntityEnd(s_, p, e, references_.unicode, glyph);
            if (end == npos || Shows(p, end)) {
                ++p;
                continue;
            }
            entities.push_back({p, end, std::move(glyph)});
            p = end;
        } else if (c == '@') {
            addresses.push_back(p++);
        } else if (c == '[' || (c == '!' && p + 1 < e && s_[p + 1] == '[')) {
            const Pos text = p + (c == '!' ? 2 : 1);
            brackets.push_back({p, text, runs.size(), true});
            p = text;
        } else if (c == ']' && !brackets.empty()) {
            const Bracket open = brackets.back();
            brackets.pop_back();
            std::string_view address;
            const Pos end = open.active ? LinkEnd(open.text, p, e, address) : npos;
            if (const Pos at = open.text - 1; end == npos && open.active)
                if (const Footnote* note = FootnoteAt(at, p)) {
                    runs.resize(open.runs);  // there is no emphasis in a label
                    const std::string number = std::to_string(note->number);
                    Fill(at, p + 1, inner(Link));
                    if (Shows(at, p + 1)) {
                        Fill(at, at + 2, rawMark);
                        Fill(p, p + 1, rawMark);
                    } else if (s_.substr(at + 2, p - at - 2) == number) {
                        Fill(at + 1, at + 2, Hidden);
                    } else if (note->number) {
                        entities.push_back({at, p + 1, "[" + number + "]"});
                    }
                    finish(at, p + 1);
                    if (links_) links_->push_back({at, p + 1, std::string(s_.substr(at + 2, p - at - 2)), LinkSpan::FootnoteReference});
                    other = true;
                }
            if (end == npos) {
                ++p;
                continue;
            }
            const bool image = s_[open.at] == '!';
            // Emphasis inside a link is separate from emphasis outside.
            std::vector<Run> inside(runs.begin() + static_cast<ptrdiff_t>(open.runs), runs.end());
            runs.resize(open.runs);
            Emphasis(inside, rawMark, [](Pos, Pos, Pos, Pos, int) {});
            for (Pos q = open.text; q < p; ++q) {
                const int style = static_cast<unsigned char>(out_[q]);
                Fill(q, q + 1, style == Hidden || style == LinkIcon || style == ImageIcon ? Hidden : inner(Link));
            }
            const bool shown = Shows(open.at, end);
            Mark(open.at, open.text, image && fixed < 0 ? ImageIcon : Hidden, shown, rawMark);
            // Put the icon only on the single ']'. It would be drawn several times if Notepad++'s URL marking split the range.
            Mark(p, p + 1, image || fixed >= 0 ? Hidden : LinkIcon, shown, rawMark);
            Mark(p + 1, end, Hidden, shown, rawMark);
            finish(open.at, end);
            AddLink(open.at, end, address);
            other |= !image;
            // A link cannot contain another link; the inner one wins.
            for (auto it = brackets.rbegin(); !image && it != brackets.rend(); ++it) {
                if (s_[it->at] == '!') continue;
                if (!it->active) break;
                it->active = false;
            }
            p = end;
        } else if (c == '*' || c == '_' || c == '~') {
            const Pos n = RunLength(p, e);
            // Like GitHub, look past any '~' next to the run.
            Pos from = p, to = p + n;
            while (from > b && s_[from - 1] == '~') --from;
            while (to < e && s_[to] == '~') ++to;
            const text::Kind before = text::KindBefore(s_, b, from), after = text::KindAt(s_.substr(to, e - to));
            using enum text::Kind;
            const bool left = after != Space && (after != Punct || before != Other);
            const bool right = before != Space && (before != Punct || after != Other);
            Run run{p, n, n, c, left, right};
            if (c == '_') {
                run.open = left && (!right || before == Punct);
                run.close = right && (!left || after == Punct);
            }
            if ((run.open || run.close) && (c != '~' || n <= 2)) runs.push_back(run);
            p += n;
        } else if (c == 'h' || c == 'w') {
            const Pos end = text::UrlEnd(s_, b, p, e);
            const bool later = end != npos ? !brackets.empty() : s_.substr(p, 4) == "http" || s_.substr(p, 4) == "www.";
            if (later) addresses.push_back(p);
            if (end == npos || !brackets.empty()) {
                ++p;
                continue;
            }
            Fill(p, end, inner(Link));
            finish(p, end);
            AddLink(p, end, s_.substr(p, end - p), c == 'w' ? "http://" : "");
            other = true;
            p = end;
        } else {
            ++p;
        }
    }

    // How many pairs of each kind start or end at each byte
    std::vector<int> change[3];
    for (auto& v : change) v.assign(runs.empty() ? 0 : e - b + 1, 0);
    Emphasis(runs, rawMark, [&](Pos open, Pos begin, Pos end, Pos close, int kind) {
        finish(open, begin);
        finish(end, close);
        ++change[kind][begin - b];
        --change[kind][end - b];
    });
    if (fixed >= 0) {
        replaceEntities();
        return other;
    }
    int open[3] = {};
    for (Pos p = b; !runs.empty() && p < e; ++p) {
        for (int k = 0; k < 3; ++k) open[k] += change[k][p - b];
        if (done[p - b]) continue;
        const int style = open[StrikeKind] ? Strike : open[StrongKind] ? (open[WeakKind] ? BoldItalic : Bold) : open[WeakKind] ? Italic : Text;
        Fill(p, p + 1, style);
    }
    Pos last = b;
    for (const Pos p : addresses) {
        if (p < last || done[p - b]) continue;
        Pos begin = p, end = p;
        while (end < e && !done[end - b]) ++end;
        if (s_[p] == '@') {
            while (begin > last && !done[begin - 1 - b]) --begin;
            end = text::EmailEnd(s_, begin, p, end, begin);
        } else {
            end = text::UrlEnd(s_, b, p, end);
        }
        if (end == npos) continue;
        Fill(begin, end, Link);
        const auto address = s_.substr(begin, end - begin);
        AddLink(begin, end, address, s_[p] == 'w' ? "http://" : s_[p] == '@' && address.find(':') == npos ? "mailto:" : "");
        other = true;
        last = end;
    }
    replaceEntities();
    return other;
}

void StyleInline(std::string_view text, std::string& styles, const References& references, bool source) {
    styles.assign(text.size(), static_cast<char>(Text));
    Line(text, source, styles, references).Inline(0, text.size());
}

}  // namespace markdown
