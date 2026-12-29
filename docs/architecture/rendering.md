# Rendering

Rendering is split between a frame description, the `RenderScene`, and a `Renderer` that draws it. The engine has no GPU code of its own: renderers are classes found by name in `ClassDB`.

## Renderer

`Renderer` is an abstract reflected class. A backend implements `_render_scene`, which draws one snapshot, and `_on_resize`. `NullRenderer` does nothing and is what a headless run uses, so a dedicated server needs neither a display nor a graphics driver.

`RenderingServer::init()` picks the renderer: `NullRenderer` when headless, otherwise the `rendering/renderer` setting, otherwise the first concrete renderer it finds. Because the choice is made by name, adding a backend means adding a class.

## Compatibility renderer

`CompatibilityRenderer` draws on GPUs that Vex cannot use. It needs OpenGL 3.3, or OpenGL ES 3.0 when that is missing. Select it with `--renderer=CompatibilityRenderer` or the `rendering/renderer` setting, which can be stored per machine. There is no automatic fallback when Vex fails to start.

An executable with Vex linked in needs the Vulkan loader, or DX12 on Windows, just to start. For machines without them, build with `--enable_vex_renderer=n`, which also makes this renderer the default.

It lights meshes with the same model as `VexRenderer`, in one forward pass, with these limits:

- no shadows, and at most 16 lights;
- base color is the only texture it samples;
- a `ShaderMaterial` is drawn as the standard material.

Its shader is written in Slang and compiled when the renderer starts, from `engine://shaders/compatibility.slang` or else the copy embedded in the executable. `compile_slang_to_glsl` turns it into SPIR-V and then, with SPIRV-Cross, into GLSL 330 or GLSL ES 300, because Slang's own GLSL output is always version 450. Slang's `slang-compiler` and `slang-glslang` libraries therefore ship with the executable even when Vex is disabled.

The engine's window is not created for OpenGL, so the constructor lets SDL's own GL renderer convert it before creating a context. That context moves to the render thread, which macOS does not allow.

## RenderScene

`RenderScene` is a snapshot of one frame: the camera, the entities to draw with their mesh and material, the lights and the environment. It is built from copy-on-write vectors, so copying it is free and only the first write after a copy pays.

## Two threads, two buffers

The game thread writes the next frame while the render thread draws the last one.

1. The game thread clears the write buffer, fills it, and commits. Committing flips the buffers and wakes the render thread.
2. The render thread copies the read buffer, which is free, and draws the copy. The game thread can start writing the other buffer right away.

With `rendering/single_thread`, or when headless, there is no render thread: the commit draws the scene inline.

The systems that fill the scene are in the rendering ECS module, which runs in the world's pre-store and on-store phases ([World](world.md)).
