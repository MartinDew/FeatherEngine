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

protected:
    SID _render_handle;

public:

    // Set by the rendering layer, which owns the server handle
    void set_sid(SID sid) { _render_handle = sid; }

    SID get_sid() const override
    {
        return _render_handle;
    };

};

} // namespace feather