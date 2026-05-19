#include "Include_i.h"

//
// Version functions
//
STATUS defaultGetOsVersion(PCHAR pResult, UINT32 len)
{
    STATUS retStatus = STATUS_SUCCESS;
    INT32 requiredLen;
    struct utsname name;

    CHK(pResult != NULL, STATUS_NULL_ARG);

    if (uname(&name) >= 0) {
        requiredLen = SNPRINTF(pResult, len, (PCHAR) "%s/%s", name.sysname, name.release);
    } else {
        requiredLen = SNPRINTF(pResult, len, (PCHAR) "%s", (PCHAR) "posix/unknown");
    }

    CHK(requiredLen > 0 && requiredLen < len, STATUS_NOT_ENOUGH_MEMORY);

CleanUp:
    return retStatus;
}

STATUS defaultGetPlatformName(PCHAR pResult, UINT32 len)
{
    STATUS retStatus = STATUS_SUCCESS;
    INT32 requiredLen;
    struct utsname name;

    CHK(pResult != NULL, STATUS_NULL_ARG);

    if (uname(&name) >= 0) {
        requiredLen = SNPRINTF(pResult, len, (PCHAR) "%s", name.machine);
    } else {
        requiredLen = SNPRINTF(pResult, len, (PCHAR) "%s", (PCHAR) "unknownArch");
    }

    CHK(requiredLen > 0 && requiredLen < len, STATUS_NOT_ENOUGH_MEMORY);

CleanUp:
    return retStatus;
}

STATUS defaultGetCompilerInfo(PCHAR pResult, UINT32 len)
{
    STATUS retStatus = STATUS_SUCCESS;
    INT32 requiredLen;

    CHK(pResult != NULL, STATUS_NULL_ARG);

#define __xstr__(s) __str__(s)
#define __str__(s)  #s
#if defined(__clang__)
    requiredLen = SNPRINTF(pResult, len, (PCHAR) "%s/%s.%s.%s", (PCHAR) "Clang", (PCHAR) __xstr__(__clang_major__), (PCHAR) __xstr__(__clang_minor__),
                           (PCHAR) __xstr__(__clang_patchlevel__));
#elif defined(__GNUC__)
    requiredLen = SNPRINTF(pResult, len, (PCHAR) "%s/%s.%s.%s", (PCHAR) "GCC", (PCHAR) __xstr__(__GNUC__), (PCHAR) __xstr__(__GNUC_MINOR__),
                           (PCHAR) __xstr__(__GNUC_PATCHLEVEL__));
#else
    requiredLen = SNPRINTF(pResult, len, (PCHAR) "%s", (PCHAR) "UnknownCompiler");
#endif
#undef __str__
#undef __xstr__

    CHK(requiredLen > 0 && (UINT32) requiredLen < len, STATUS_NOT_ENOUGH_MEMORY);

CleanUp:
    return retStatus;
}

getPlatformName globalGetPlatformName = defaultGetPlatformName;
getOsVersion globalGetOsVersion = defaultGetOsVersion;
getCompilerInfo globalGetCompilerInfo = defaultGetCompilerInfo;
