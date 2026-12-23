#pragma once
#include "Global.hpp"

LONG WINAPI WriteDumpOfCrash(EXCEPTION_POINTERS* exception);
LPTOP_LEVEL_EXCEPTION_FILTER WINAPI KeepExceptionFilter(LPTOP_LEVEL_EXCEPTION_FILTER filter);
