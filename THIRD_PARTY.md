# Third-party notices

My MIT licence covers my changes. The original programs and data stay with their owners. I don't include them here.

## Source inputs

I fetch [Tempest Collection](https://github.com/jedeyesniv-art/Tempest-Collection/tree/3532b9f6c291790b5760d428f57a32282e935a90) at `3532b9f6c291790b5760d428f57a32282e935a90`. The archive's SHA-256 is `a25bb754add07b2bd05ecd3e83dd040a2dd393fdbc82a585aacb280b8afbe7e8`. I found no licence for the Space Giraffe Direct3D 9 helper or its exports. I apply [my edits](tools/edits.py) to the downloaded helper in the build directory.

The [Gridrunner Collection](https://github.com/jedeyesniv-art/Gridrunner-Collection/tree/56f066435680b1faab7f1dd80805dc073faa234b/src/grrev) helper is MIT-0, Copyright 2026 John. I fetch `56f066435680b1faab7f1dd80805dc073faa234b` with archive SHA-256 `fc4453cc73697aae1b8615dccbae39cc86e58c6515a14436862e2ad3314252f6`.

## Graphics

I use the COM interface declarations from [DXVK 3.2.1](https://github.com/doitsujin/dxvk/blob/v3.2.1/src/d3d9/d3d9_interfaces.h) under the zlib licence. Proton supplies DXVK at runtime.

CMake downloads these Khronos archives and checks their SHA-256 hashes.

| Source | Licence | Commit | SHA-256 |
|---|---|---|---|
| [OpenXR SDK](https://github.com/KhronosGroup/OpenXR-SDK) | Apache-2.0 | `24a1f2b92d212501a2b1b8d30ffd53abf55fcfa8` | `492967376e28a01337874ffdef11c06e5e6aaa9d50d00efad4767f46939a48fd` |
| [Vulkan Headers](https://github.com/KhronosGroup/Vulkan-Headers) | Apache-2.0 or MIT for the headers | `acfab6aba75fef5a054ad0e30e4a73081ad38492` | `6f89109aa6f040871a8c47544ab254d27b22a9050f1687dcd9f9d7132b34495d` |
