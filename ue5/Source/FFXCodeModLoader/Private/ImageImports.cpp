#include "ImageImports.h"

FImageImports::FImageImports(const void* ImageBase)
    : Base(static_cast<uint8*>(const_cast<void*>(ImageBase)))
    , Headers(reinterpret_cast<const IMAGE_NT_HEADERS64*>(Base + reinterpret_cast<const IMAGE_DOS_HEADER*>(Base)->e_lfanew))
{
}
