/* stdarg.h - variable arguments (C89 4.8; devsys step 34, D88).
 *
 * wcc passes every argument on the stack, the first at the lowest address,
 * each in its promoted type: a char or short as an int (2 bytes, the value
 * in the low byte at the higher address: the 6809 is big-endian), a float
 * as a double. So the argument after a parameter starts just past it, at
 * (char *) &last + sizeof last -- for a char parameter too, since &c is
 * its low byte. va_arg steps over a type's slot, a 1-byte type's being 2
 * bytes, and reads the value at the slot's end. No register parameters:
 * the last named one must have an address. */

#ifndef _STDARG_H_
#define _STDARG_H_

typedef char *va_list;

#define _VA_SLOT(t)         (sizeof (t) < 2 ? 2 : sizeof (t))
#define va_start(ap, last)  ((ap) = (char *) &(last) + sizeof (last))
#define va_arg(ap, t)       (*(t *) (((ap) += _VA_SLOT(t)) - sizeof (t)))
#define va_end(ap)          ((ap) = (char *) 0)

#endif /* _STDARG_H_ */
