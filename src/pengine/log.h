#ifndef PE_LOG_H
#define PE_LOG_H

#ifdef ANDROID
    #include <android_native_app_glue.h>
    #include <android/log.h>

    #define APP_NAME "pavonstudios"
    #define LOG(...) ((void)__android_log_print(ANDROID_LOG_ERROR, APP_NAME, __VA_ARGS__))
    #define ALOGI(...) ((void)__android_log_print(ANDROID_LOG_INFO, APP_NAME, __VA_ARGS__))
    #define ALOGW(...) ((void)__android_log_print(ANDROID_LOG_WARN, APP_NAME, __VA_ARGS__))
    #define ALOGE(...) ((void)__android_log_print(ANDROID_LOG_ERROR, APP_NAME, __VA_ARGS__))
#else
    #include <stdio.h>
    #define LOG printf
#endif//DEF ANDROID

#define LOGW(t) printf(t); printf("\n")

#include <stdbool.h>

//INFO progress messages only show when the program runs with PE_DEBUG set.
//what went wrong is told with LOG() and always shows
extern bool pe_debug;
#define PE_DEBUG_LOG(...)                                                      \
  do {                                                                         \
    if (pe_debug)                                                              \
      LOG(__VA_ARGS__);                                                        \
  } while (0)

#endif // !PE_LOG_H
