# The same as vcpkg's own x86-windows-static-md, plus the toolset that the projects use. Without it vcpkg builds the libraries
# with the newest toolset installed, and MSVC does not support linking those using an older one.
set(VCPKG_TARGET_ARCHITECTURE x86)
set(VCPKG_CRT_LINKAGE dynamic)
set(VCPKG_LIBRARY_LINKAGE static)
set(VCPKG_PLATFORM_TOOLSET v143)
