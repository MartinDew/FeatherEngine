export module feather.webgpu_renderer;

export import feather.rendering;

export import :renderer;
export import :wgsl_compiler;
export import :register_webgpu_renderer_types;

export namespace feather {

FEATHER_WEBGPU_RENDERER_API void register_webgpu_renderer();

FEATHER_WEBGPU_RENDERER_API void unregister_webgpu_renderer();

} //namespace feather
