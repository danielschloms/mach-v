#pragma once

#define LITTLEENDIAN 1
#define INLINE inline

#ifdef SF_THREAD_LOCAL
#define THREAD_LOCAL thread_local
#else
#define THREAD_LOCAL
#endif

#define SOFTFLOAT_BUILTIN_CLZ
#define SOFTFLOAT_INTRINSIC_INT128