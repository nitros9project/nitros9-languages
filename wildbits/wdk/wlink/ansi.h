#ifndef _ANSI_H_
#define _ANSI_H_
#if !defined(_OS9) || defined(_CMOC_VERSION_)
# ifndef _OP
#  define _OP(x) x
# endif
# define _VOID		void
# define _VOIDPTR	void *
#else /* _OS9 */
# ifndef _OP
#  define _OP(x) ()
# endif
# define _VOID
# define _VOIDPTR	char *
# define const
# define restrict
# define volatile
#endif /* _OS9 */
#endif /* _ANSI_H_ */
