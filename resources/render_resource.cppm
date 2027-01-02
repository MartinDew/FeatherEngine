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

export namespace feather {

class FEATHER_RESOURCES_API RenderResource : public Resource {
	FCLASS(abstract);

protected:
	std::atomic<SID> _render_handle { SID::invalid() };

public:
	// Set by the rendering layer, which owns the server handle, on the thread that loaded the resource. Other threads
	// can already hold the resource by then, and read an invalid SID until it is set.
	void set_sid(SID sid) { _render_handle.store(sid, std::memory_order_release); }

	SID get_sid() const override { return _render_handle.load(std::memory_order_acquire); };
};

} // namespace feather
