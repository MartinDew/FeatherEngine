module feather.rendering;

import std.compat;

namespace feather {

RenderScene::RenderScene() = default;
RenderScene::RenderScene(const RenderScene&) = default;

RenderScene& RenderScene::operator=(const RenderScene&) = default;
RenderScene::RenderScene(RenderScene&&) noexcept = default;
RenderScene& RenderScene::operator=(RenderScene&&) noexcept = default;

void RenderScene::add_view(const RenderView& view) {
	_views.push_back(view);
}

const CowVector<RenderView>& RenderScene::get_views() const noexcept {
	return _views;
}

void RenderScene::add_blit(const RenderBlit& blit) {
	_blits.push_back(blit);
}

const CowVector<RenderBlit>& RenderScene::get_blits() const noexcept {
	return _blits;
}

void RenderScene::add_entity(const EntityRender& entity) {
	_entities.push_back(entity);
}

void RenderScene::reserve_entities(size_t count) {
	_entities.reserve(count);
}

const CowVector<RenderScene::EntityRender>& RenderScene::get_entities() const noexcept {
	return _entities;
}

size_t RenderScene::get_entity_count() const noexcept {
	return _entities.size();
}

const RenderScene::EnvironmentSettings& RenderScene::get_environment() const noexcept {
	return _environment;
}

void RenderScene::set_environment(const EnvironmentSettings& env) {
	_environment = env;
}

void RenderScene::add_light(const Light& light) {
	_lights.push_back(light);
}

void RenderScene::reserve_lights(size_t count) {
	_lights.reserve(count);
}

const CowVector<Light>& RenderScene::get_lights() const noexcept {
	static CowVector<Light> default_light {
		{ .type = LightType::Directional,
		  .position = Vector3::zero,
		  .direction = Vector3 { -0.5f, -1.0f, -1.f },
		  .color = Color(1.0f, 1.0f, 1.0f, 1.0f),
		  .intensity = 10.0f,
		  .cast_shadows = true },
	};

	return _lights.empty() ? default_light : _lights;
}

size_t RenderScene::get_light_count() const noexcept {
	return std::max<size_t>(_lights.size(), 1);
}

void RenderScene::clear() {
	_views.clear();
	_blits.clear();
	_entities.clear();
	_lights.clear();
}

} //namespace feather
