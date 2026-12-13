#undef assert
#ifdef NDEBUG
#define assert(e) ((void)0)
#else
void __assert(const char *expr, const char *file, unsigned line, const char *func);
#define assert(e) ((e) ? (void)0 : __assert(#e, __FILE__, __LINE__, __func__))
#endif
