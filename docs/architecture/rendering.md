# Rendering

Rendering is split between a frame description, the `RenderScene`, and a `Renderer` that draws it. The engine has no GPU code of its own: renderers are classes found by name in `ClassDB`.

## Renderer

`Renderer` is an abstract reflected class. A backend implements `_render_scene`, which draws one snapshot, and `_on_resize`. `NullRenderer` does nothing and is what a headless run uses, so a dedicated server needs neither a display nor a graphics driver.

`RenderingServer::init()` picks the renderer: `NullRenderer` when headless, otherwise the `rendering/renderer` setting, otherwise the first concrete renderer it finds. Because the choice is made by name, adding a backend means adding a class.

## WebGPU renderer

`WebGpuRenderer` draws on GPUs that Vex cannot use. It goes through [wgpu-native](https://github.com/gfx-rs/wgpu-native), which picks a backend the machine supports: Vulkan, DX12, OpenGL 3.3 or OpenGL ES 3.0. Select it with `--renderer=WebGpuRenderer` or the `rendering/renderer` setting, which can be stored per machine. There is no automatic fallback when Vex fails to start.

An executable with Vex linked in needs a working Vulkan driver, or DX12 on Windows, just to start. For machines without them, build with `--enable_vex_renderer=n`, which also makes this renderer the default. wgpu-native loads Vulkan and OpenGL at runtime, so neither has to be installed for the executable to start.

It lights meshes with the same model as `VexRenderer`, in one forward pass, with these limits:

- no shadows, and at most 16 lights;
- base color is the only texture it samples, and 32-bit float textures are drawn white on GPUs that cannot filter them;
- a `ShaderMaterial` is drawn as the standard material.

Its shader is written in Slang and compiled to WGSL by `compile_slang_to_wgsl` when the renderer starts, from `engine://shaders/webgpu_forward.slang` or else the copy embedded in the executable. The `wgpu_native` and `slang-compiler` libraries therefore ship with the executable.

The shader must keep to one uniform block and one texture. Some OpenGL 3.3 drivers list `GL_ARB_compute_shader`, and on those wgpu leaves every block and texture at slot 0, so a second one would silently read the first one's data. Each draw therefore gets its own copy of the frame's uniforms.

### Adding macOS

wgpu-native runs on Metal, but the module is disabled on macOS. Enabling it takes:

1. **Window.** In `create_surface`, create a view with `SDL_Metal_CreateView`, get its `CAMetalLayer` with `SDL_Metal_GetLayer`, and pass that as a `WGPUSurfaceSourceMetalLayer`. The view must be created on the main thread, where renderers are constructed, and destroyed with `SDL_Metal_DestroyView` after the surface is released. Add Metal to `get_backend_name`.
2. **Slang.** `thirdparty/packages/slang.lua` only downloads the Linux and Windows releases. Add the macOS ones for `arm64` and `x86_64`, and allow `macosx` in `on_install`. The `wgpu-native` package already covers macOS.
3. **Libraries.** `webgpu_renderer.deploy_runtime` and `feather.deploy_shared_deps` copy `.so` and `.dll` files. Make both copy `.dylib` files too, and add `@loader_path` rpaths where Linux uses `$ORIGIN`.
4. **Guards.** Remove the `macosx` checks around `enable_webgpu_renderer` in `modules/webgpu_renderer/xmake.lua` and `thirdparty/xmake.lua`.

Then test on a Mac, since rendering happens on the render thread there as well.

## RenderScene

`RenderScene` is a snapshot of one frame: the camera, the entities to draw with their mesh and material, the lights and the environment. It is built from copy-on-write vectors, so copying it is free and only the first write after a copy pays.

## Two threads, two buffers

The game thread writes the next frame while the render thread draws the last one.

1. The game thread clears the write buffer, fills it, and commits. Committing flips the buffers and wakes the render thread.
2. The render thread copies the read buffer, which is free, and draws the copy. The game thread can start writing the other buffer right away.

With `rendering/single_thread`, or when headless, there is no render thread: the commit draws the scene inline.

The systems that fill the scene are in the rendering ECS module, which runs in the world's pre-store and on-store phases ([World](world.md)).
