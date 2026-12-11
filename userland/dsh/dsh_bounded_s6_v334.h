
/* Only for admitted nonnegative values 0..511:
 * 171/1024 = 1/6 + 1/3072; error < 1/6 over the domain.
 * The product fits signed 36-bit and ordinary hosted signed int.
 * GCC PDP-6 otherwise emits a full-width MUL/DIV sequence.
 * KCC asm() cannot express operand constraints: use signed C.
 */
#ifndef DSH_BOUNDED_S6_V334_H
#define DSH_BOUNDED_S6_V334_H
#if defined(__GNUC__) && defined(DSH_NATIVE_RUN_V202)
static __inline__ __attribute__((always_inline)) unsigned int
dsh_q6_v334(unsigned int n)
{
    __asm__("imuli %0,0253\n\tlsh %0,-012" : "+r"(n) : : "cc");
    return n;
}
static __inline__ __attribute__((always_inline)) unsigned int
dsh_mul6_v334(unsigned int n)
{
    __asm__("imuli %0,6" : "+r"(n) : : "cc");
    return n;
}
#else
#define dsh_q6_v334(n) ((unsigned int)(((int)(n)*171)>>10))
#define dsh_mul6_v334(n) ((unsigned int)((int)(n)*6))
#endif
#endif
