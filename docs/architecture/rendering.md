# Rendering

Rendering is split between a frame description, the `RenderScene`, and a `Renderer` that draws it. The engine has no GPU code of its own: renderers are classes found by name in `ClassDB`.

## Renderer

`Renderer` is an abstract reflected class. A backend implements `_render_scene`, which draws one snapshot, and `_on_resize`. `NullRenderer` does nothing and is what a headless run uses, so a dedicated server needs neither a display nor a graphics driver.

`RenderingServer::init()` picks the renderer: `NullRenderer` when headless, otherwise the `rendering/renderer` setting, otherwise the first concrete renderer it finds. Because the choice is made by name, adding a backend means adding a class.

## RenderScene

`RenderScene` is a snapshot of one frame: the camera, the entities to draw with their mesh and material, the lights and the environment. It is built from copy-on-write vectors, so copying it is free and only the first write after a copy pays.

## Two threads, two buffers

The game thread writes the next frame while the render thread draws the last one.

1. The game thread clears the write buffer, fills it, and commits. Committing flips the buffers and wakes the render thread.
2. The render thread copies the read buffer, which is free, and draws the copy. The game thread can start writing the other buffer right away.

With `rendering/single_thread`, or when headless, there is no render thread: the commit draws the scene inline.

The systems that fill the scene are in the rendering ECS module, which runs in the world's pre-store and on-store phases ([World](world.md)).
