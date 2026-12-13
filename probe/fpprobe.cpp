#include <cstdio>
#include <cmath>
#include <unicode/timezone.h>
#include <unicode/calendar.h>
using namespace icu;
volatile double a = 1765468800000.0, b = 86400000.0; volatile long long ll = 1765468800123LL;
int main()
{
    std::printf("div=%.3f floor=%.1f mod=%.1f l2d=%.1f d2l=%lld sqrt2=%.6f\n", a / b, std::floor(a / b), std::fmod(a, b),
                (double)ll, (long long)a, std::sqrt(2.0));
    TimeZone *tz = TimeZone::createTimeZone("Europe/Kyiv");
    int32_t raw, dst; UErrorCode e = U_ZERO_ERROR;
    tz->getOffset(1765468800000.0, false, raw, dst, e);   // 2025-12-11
    std::printf("raw=%d dst=%d %s\n", raw, dst, u_errorName(e));
    tz->getOffset(1752192000000.0, false, raw, dst, e);   // 2025-07-11
    std::printf("summer raw=%d dst=%d\n", raw, dst);
    TimeZone *b2 = TimeZone::createTimeZone("Europe/Berlin");
    std::printf("berlin raw=%d\n", b2->getRawOffset());
}
