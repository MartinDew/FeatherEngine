export module feather.compatibility_renderer;

export import feather.rendering;

export import :renderer;
export import :glsl_compiler;
export import :register_compatibility_renderer_types;

export namespace feather {

FEATHER_COMPATIBILITY_RENDERER_API void register_compatibility_renderer();

FEATHER_COMPATIBILITY_RENDERER_API void unregister_compatibility_renderer();

} //namespace feather
