#pragma once

#if defined(RAPHENGINE_STATIC)
#    define RAPHENGINE_API
#elif defined(_WIN32)
#    ifdef RAPHENGINE_EXPORTS
#        define RAPHENGINE_API __declspec(dllexport)
#    else
#        define RAPHENGINE_API __declspec(dllimport)
#    endif
#else
#    ifdef RAPHENGINE_EXPORTS
#        define RAPHENGINE_API __attribute__((visibility("default")))
#    else
#        define RAPHENGINE_API
#    endif
#endif

#define RAYCAST_DEBUG 0

#define RMLUI_DEBUG 0
