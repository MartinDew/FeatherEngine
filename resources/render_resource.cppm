module;

#include <framework/reflection_macros.h>

#ifndef FEATHER_REFLECTION_PARSER
#include "render_resource.gen.h"
#endif

export module feather.resources:render_resource;

import std.compat;
import feather.framework;
import feather.reflection;
import :resource;

export namespace feather
{

class FEATHER_RESOURCES_API RenderResource : public Resource
{
    FCLASS();

    friend class RenderingServer;
    friend class Renderer;
protected:
    SID _render_handle;

public:

    SID get_sid() const override
    {
        return _render_handle;
    };

};

} // namespace feather