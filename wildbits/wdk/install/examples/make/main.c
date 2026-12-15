/* main.c - make example: one function from util.c, one from dbl.a */
#include <stdio.h>

int main ()
{
    printf ("mkdemo: %d %d\n", add (2, 3), twice (21));
    return 0;
}
