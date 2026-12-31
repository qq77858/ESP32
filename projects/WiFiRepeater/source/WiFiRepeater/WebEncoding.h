#pragma once
#include <stddef.h>

// Pure allocation-free Accept-Encoding negotiation for the authenticated page.
namespace wr {
enum class PageEncoding { Identity, Gzip, NotAcceptable };
namespace webencoding {
inline bool ows(char c) { return c == ' ' || c == '\t'; }
inline char lower(char c) { return c >= 'A' && c <= 'Z' ? char(c + 'a' - 'A') : c; }
inline void trim(const char*& begin, const char*& end) {
    while (begin < end && ows(*begin)) ++begin;
    while (begin < end && ows(end[-1])) --end;
}
inline bool equals(const char* begin, const char* end, const char* literal) {
    while (begin < end && *literal) {
        if (lower(*begin++) != *literal++) return false;
    }
    return begin == end && !*literal;
}
// Strict RFC weight grammar; return -1 for a malformed q value.
inline int parseQ(const char* begin, const char* end) {
    trim(begin,end);
    if (begin == end || (*begin != '0' && *begin != '1')) return -1;
    const bool one = *begin++ == '1';
    int q = one ? 1000 : 0;
    if (begin == end) return q;
    if (*begin++ != '.') return -1;
    int places = 0, base = 100;
    for (; begin < end; ++begin) {
        if (*begin < '0' || *begin > '9' || (one && *begin != '0') || places == 3) return -1;
        if (!one) q += (*begin - '0') * base;
        base /= 10; ++places;
    }
    return q;
}
inline int codingQ(const char* p, const char* end) {
    if (p == end) return 1000;
    if (*p++ != ';') return 0;
    while (p < end && ows(*p)) ++p;
    if (p == end || lower(*p++) != 'q') return 0;
    while (p < end && ows(*p)) ++p;
    if (p == end || *p++ != '=') return 0;
    const int q = parseQ(p,end);
    return q < 0 ? 0 : q;
}
// Duplicate entries: use the minimum declared weight, so an explicit denial
// cannot be overridden by a later contradictory duplicate.
inline void merge(int& existing, int q) {
    if (existing < 0 || q < existing) existing = q;
}
} // namespace webencoding
inline PageEncoding selectPageEncoding(const char* value) {
    using namespace webencoding;
    if (!value || !*value) return PageEncoding::Identity;
    int gzip = -1, identity = -1, star = -1;
    const char* p=value;
    while (*p) {
        const char* begin=p;
        while (*p && *p != ',') ++p;
        const char* end=p;
        if (*p) ++p;
        trim(begin,end);
        if (begin == end) continue;
        const char* tokenEnd=begin;
        while (tokenEnd < end && *tokenEnd != ';') ++tokenEnd;
        const char* param=tokenEnd;
        trim(begin,tokenEnd);
        int* weight=nullptr;
        if (equals(begin,tokenEnd,"gzip")) weight=&gzip;
        else if (equals(begin,tokenEnd,"identity")) weight=&identity;
        else if (equals(begin,tokenEnd,"*")) weight=&star;
        if (weight) merge(*weight,codingQ(param,end));
    }
    // Missing explicit gzip => use wildcard if present. Identity is permitted
    // by default, except when explicitly forbidden or a zero wildcard excludes it.
    const int gzipQ=gzip>=0?gzip:(star>=0?star:0);
    const int identityQ=identity>=0?identity:(star==0?0:1000);
    if (gzipQ>0 && gzipQ>=identityQ) return PageEncoding::Gzip;
    if (identityQ>0) return PageEncoding::Identity;
    if (gzipQ>0) return PageEncoding::Gzip;
    return PageEncoding::NotAcceptable;
}
} // namespace wr
