#include "Include_i.h"

//
// Default dynamic library loading functions
//
PVOID defaultDlOpen(PCHAR filename, UINT32 flag)
{
    return dlopen((const PCHAR) filename, flag);
}

INT32 defaultDlClose(PVOID handle)
{
    return dlclose(handle);
}

PVOID defaultDlSym(PVOID handle, PCHAR symbol)
{
    return dlsym(handle, symbol);
}

PCHAR defaultDlError()
{
    return (PCHAR) dlerror();
}

dlOpen globalDlOpen = defaultDlOpen;
dlClose globalDlClose = defaultDlClose;
dlSym globalDlSym = defaultDlSym;
dlError globalDlError = defaultDlError;
