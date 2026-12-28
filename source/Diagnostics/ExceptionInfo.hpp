#pragma once

/* Inspired by Dr. Dobb's "Visual C++ Exception-Handling Instrumentation"
 * article.
 * https://www.drdobbs.com/windows/visual-c-exception-handling-instrumentat/184416600
 *
 * Additional struct information from Geoff Chappell's website.
 * http://www.geoffchappell.com/studies/msvc/language/predefined/
 *
 * Modifications based on latest CRT source
 * Further modifications used from ExceptionalC++ Caphyon Conference
 * https://ciura.ro/presentations/2021/Conferences/Exceptional%20C++%20-%20Victor%20Ciura%20-%20Meeting%20C++%202021.pdf
 */

#include <windows.h>

/** @brief What the C++ runtime knows about a thread. */
struct __vcrt_ptd
{
	// C++ Exception Handling (EH) state
	unsigned long _NLG_dwCode;      // Required by NLG routines
	unexpected_handler _unexpected; // unexpected() routine
	void* _translator;              // S.E. translator
	void* _purecall;                // called when pure virtual happens
	void* _curexception;            // current exception
	void* _curcontext;              // current exception context
	int _ProcessingThrow;           // for uncaught_exception
	void* _curexcspec;              // for handling exceptions thrown from std::unexpected
	int _cxxReThrow;                // true if it's a rethrown C++ exception

#if defined _M_X64 || defined _M_ARM || defined _M_ARM64 || defined _M_HYBRId
	void* _pExitContext;
	void* _pUnwindContext;
	void* _pFrameInfoChain;
	uintptr_t _ImageBase;
	uintptr_t _ThrowImageBase;
	void* _pForeignException;
	int _CatchStateInParent; // Used to link together the catch funclet with the
	                         // parent. During dispatch contains state
	                         // associated with catch in the parent. During
	                         // unwind represents the current unwind state that
	                         // is resumed to during collided unwind and used to
	                         // look for handlers of the throwing dtor.
#elif defined _M_IX86
	void* _pFrameInfoChain;
#endif
};

/**
 * @brief A function of the C++ runtime that finds one member of its data about the thread.
 * @return The address of the member.
 */
extern "C" __vcrt_ptd* __cdecl __current_exception_context();

/**
 * @brief Finds what the C++ runtime knows about the exception of this thread.
 * @return The data of the runtime.
 */
inline const __vcrt_ptd* GetExceptionData()
{
	// The runtime only gives the address of one member
	return reinterpret_cast<const __vcrt_ptd*>(reinterpret_cast<const BYTE*>(__current_exception_context()) - offsetof(__vcrt_ptd, _curcontext));
}

/**
 * @brief Finds the exception that is being handled.
 * @return What has happened, or null outside of a catch block.
 */
inline const EXCEPTION_RECORD* GetCurrentExceptionRecord()
{
	return static_cast<const EXCEPTION_RECORD*>(GetExceptionData()->_curexception);
}

/**
 * @brief Finds the state of the processor for the exception that is being handled.
 * @return The registers, or null outside of a catch block.
 */
inline const _CONTEXT* GetCurrentExceptionContext()
{
	return static_cast<const _CONTEXT*>(GetExceptionData()->_curcontext);
}

//-----------------------------------------------------------------------------------------------------------
// These definitions are based on assembly listings produced by the compiler
// (/FAs) rather than built-in ones
//-----------------------------------------------------------------------------------------------------------

#pragma pack(push, ehdata, 4)

/** @brief Where a base class is in an object. */
struct msvc__PMD
{
	int mdisp;
	int pdisp;
	int vdisp;
};

using msvc__PMFN = void (*)();

#pragma warning(disable : 4200)
#pragma pack(push, _TypeDescriptor, 8)
/** @brief A type, with its name. */
struct msvc__TypeDescriptor
{
	const void* pVFTable;
	void* spare;
	char name[];
};
#pragma pack(pop, _TypeDescriptor)
#pragma warning(default : 4200)

/** @brief A type that a catch block can have for an exception. */
struct msvc__CatchableType
{
	unsigned int properties;
	msvc__TypeDescriptor* pType;
	msvc__PMD thisDisplacement;
	int sizeOrOffset;
	msvc__PMFN copyFunction;
};

#pragma warning(disable : 4200)
/** @brief All types that a catch block can have for an exception. */
struct msvc__CatchableTypeArray
{
	int nCatchableTypes;
	msvc__CatchableType* arrayOfCatchableTypes[];
};
#pragma warning(default : 4200)

/** @brief What the compiler knows about an exception that is thrown. */
struct msvc__ThrowInfo
{
	unsigned int attributes;
	msvc__PMFN pmfnUnwind;
	int(__cdecl* pForwardCompat)(...);
	msvc__CatchableTypeArray* pCatchableTypeArray;
};

#pragma pack(pop, ehdata)
