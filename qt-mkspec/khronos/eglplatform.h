/* eglplatform.h - QNX 6.5 (Screen) native types for the Khronos EGL headers taken from qtbase's 3rdparty/angle. */
#ifndef __eglplatform_h_
#define __eglplatform_h_
#include <KHR/khrplatform.h>
#ifndef EGLAPI
#define EGLAPI KHRONOS_APICALL
#endif
#ifndef EGLAPIENTRY
#define EGLAPIENTRY KHRONOS_APIENTRY
#endif
#define EGLAPIENTRYP EGLAPIENTRY *
typedef int EGLNativeDisplayType;
typedef void *EGLNativeWindowType;     /* screen_window_t */
typedef void *EGLNativePixmapType;     /* screen_pixmap_t */
typedef EGLNativeDisplayType NativeDisplayType;
typedef EGLNativePixmapType NativePixmapType;
typedef EGLNativeWindowType NativeWindowType;
typedef khronos_int32_t EGLint;
#if defined(__cplusplus)
#define EGL_CAST(type, value) (static_cast<type>(value))
#else
#define EGL_CAST(type, value) ((type) (value))
#endif
#endif
