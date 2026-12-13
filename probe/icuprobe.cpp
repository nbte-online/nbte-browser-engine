// icuprobe.cpp - ICU 74 static on QNX: case mapping, word breaking, collation, a time zone.
#include <cstdio>
#include <unicode/brkiter.h>
#include <unicode/coll.h>
#include <unicode/unistr.h>
#include <unicode/timezone.h>
#include <unicode/uversion.h>
using namespace icu;
int main()
{
    UErrorCode e = U_ZERO_ERROR;
    UnicodeString s = UnicodeString::fromUTF8("Привіт, світе! Straße");
    std::string up; UnicodeString(s).toUpper(Locale("uk")).toUTF8String(up);
    std::printf("ICU %s upper: %s\n", U_ICU_VERSION, up.c_str());
    BreakIterator *bi = BreakIterator::createWordInstance(Locale("uk"), e);
    bi->setText(s); int words = 0;
    for (int p = bi->first(); p != BreakIterator::DONE; p = bi->next()) if (bi->getRuleStatus() >= UBRK_WORD_LETTER) words++;
    std::printf("words=%d (%s)\n", words, u_errorName(e));
    Collator *c = Collator::createInstance(Locale("uk"), e);
    std::printf("collate ї<я: %d (%s)\n", c->compare(UnicodeString::fromUTF8("ї"), UnicodeString::fromUTF8("я")) < 0, u_errorName(e));
    TimeZone *tz = TimeZone::createTimeZone("Europe/Kyiv"); UnicodeString id; tz->getID(id);
    std::string ids; id.toUTF8String(ids); std::printf("tz %s offset=%d\n", ids.c_str(), tz->getRawOffset() / 3600000);
    return U_FAILURE(e);
}
