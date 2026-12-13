#ifndef _QNX_MATH_H
#define _QNX_MATH_H
#define HUGE_VAL __builtin_huge_val()
#define INFINITY __builtin_inff()
#define NAN __builtin_nanf("")
#define M_PI 3.14159265358979323846
#define isnan(x) __builtin_isnan(x)
#define isinf(x) __builtin_isinf(x)
#define isfinite(x) __builtin_isfinite(x)
double sin(double); double cos(double); double tan(double); double asin(double); double acos(double);
double atan(double); double atan2(double, double); double sqrt(double); double pow(double, double);
double exp(double); double log(double); double log10(double); double floor(double); double ceil(double);
double fabs(double); double fmod(double, double); double round(double); double trunc(double);
double rint(double); double hypot(double, double); double modf(double, double *); double ldexp(double, int);
double frexp(double, int *);
float sinf(float); float cosf(float); float sqrtf(float); float floorf(float); float ceilf(float);
float fabsf(float); float roundf(float); float powf(float, float); float atan2f(float, float);
long lround(double); long lrint(double); long lroundf(float);
#define M_PI_2 1.57079632679489661923
#define M_PI_4 0.78539816339744830962
#endif
