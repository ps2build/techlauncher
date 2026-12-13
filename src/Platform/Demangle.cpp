#include <cstddef>

// The terminate handler of libc++abi refers to this function. This definition keeps the demangler out of the link.
extern "C" char* __cxa_demangle(const char*, char*, std::size_t*, int* const status)
{
    if (status != nullptr) *status = -1;

    return nullptr;
}
