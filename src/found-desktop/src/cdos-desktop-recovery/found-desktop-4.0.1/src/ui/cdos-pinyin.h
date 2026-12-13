#include <inttypes.h>

#ifndef __CDOS_PINYIN_H__
#define __CDOS_PINYIN_H__

int cdos_utf8_to_pinyin (const char *from, char **result);

const char *cdos_utf8_to_pinyin_fast (const char *from);

int cdos_pinyin_match (const char *source, const char *pattern, int fuzzy);

int cdos_pinyin_compare (const char *s1, const char *s2);

#endif // __CDOS_PINYIN_H__
