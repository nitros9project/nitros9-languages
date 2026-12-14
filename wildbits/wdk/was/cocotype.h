                                     /*extern  char    rmactype[];*//* in chcodes.r */
#ifndef  _CTYPE_H
#define _CTYPE_H        1

#define _CONTROL       0x01
#define _UPPER         0x02
#define _LOWER         0x04
#define _DIGIT         0x08
#define _WHITE         0x10
#define _PUNCT         0x20
#define _HEXDIG        0x40

#define isascii(c)      ((unsigned)(c)<=0x7f)
#define isalpha(c)      (rmactype[c]&(_UPPER|_LOWER))
#define isupper(c)      (rmactype[c]&_UPPER)
#define islower(c)      (rmactype[c]&_LOWER)
#define isdigit(c)      (rmactype[c]&_DIGIT)
#define isxdigit(c)     (rmactype[c]&_HEXDIG)
#define isspace(c)      (rmactype[c]&_WHITE)
#define ispunct(c)      (rmactype[c]&_PUNCT)
#define isalnum(c)      (rmactype[c]&(_UPPER|_LOWER|_DIGIT))
#define isprint(c)      (rmactype[c]&(_PUNCT|_UPPER|_LOWER|_DIGIT))
#define iscntrl(c)      (rmactype[c]&_CONTROL)
#define isgraph(c)      (isprint(c)&&c!=' ')
#define _toupper(c)     ((c)&0xdf)
#define _tolower(c)     ((c)|0x20)
#define toascii(c)      ((c)&0x7f)

#endif /* ndef _CTYPE_H */
