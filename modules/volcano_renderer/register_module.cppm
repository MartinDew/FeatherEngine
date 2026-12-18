export module feather.volcano_renderer;

export import feather.rendering;

export import :renderer;
export import :register_volcano_renderer_types;

export namespace feather {
FEATHER_VOLCANO_RENDERER_API void register_volcano_renderer();

FEATHER_VOLCANO_RENDERER_API void unregister_volcano_renderer();
} //namespace feather