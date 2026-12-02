#pragma once

#include <string>
#include <vector>
#include <memory>

#include "Entity.h"
#include "ObjectShading.h"

class Object : public Entity
{
	friend class ObjectManager;
public:
	Object(const glm::vec3& position = {}, const glm::quat& rotation = glm::quat(1.f, 0.f, 0.f, 0.f), const glm::vec3& scale = { 1.f, 1.f, 1.f }, const uint32_t& modelIndex = 0, const uint32_t& textureIndex = 0);
	~Object();

	uint32_t GetIndex() const;

	void SetModel(const uint32_t& index);
	uint32_t GetModelIndex() const;

	void SetTexture(const uint32_t& index);
	uint32_t GetTextureIndex() const;

	// Multiplies the texture and vertex colours.
	Object* SetTint(const glm::vec4& tint);
	glm::vec4 GetTint() const;

	// 0 = lit normally; higher values glow. Used for lamps and hover highlights.
	Object* SetEmissive(const float& emissive);
	float GetEmissive() const;

	Object* SetVisible(const bool& visible);
	bool IsVisible() const;

	// Whether raycasts (e.g. what the player is looking at) can hit this object.
	Object* SetPickable(const bool& pickable);
	bool IsPickable() const;

	Object* SetCastsShadows(const bool& castsShadows);
	bool CastsShadows() const;
	// Only its shadow is drawn: it's in the shadow maps but never seen itself (a first person body, whose shadow the
	// player should see on the floor while the camera's inside its head).
	Object* SetShadowOnly(const bool& shadowOnly);
	bool IsShadowOnly() const;
	// Drawn as part of a merged model (one model holding many objects' geometry, where they are): not drawn, picked or
	// shadowed on its own while it is, whatever else it says, and as it was again once it isn't.
	Object* SetMerged(const bool& merged);
	bool IsMerged() const;
	// Whether it shows up in the point lights' shadow maps as well as the sun's (if it casts shadows at
	// all). Off for something whose lamp shadow could never be seen, so moving it doesn't make every
	// lamp near it redraw its map.
	Object* SetCastsLampShadows(const bool& castsLampShadows);
	bool CastsLampShadows() const;

	Object* SetShading(const ObjectShading& shading);
	ObjectShading GetShading() const;

	// Drawn over the rest of the world, as if right in front of the camera, but still lit where it
	// really is: for a first person view model, so the arm and what it holds never go into a wall.
	Object* SetInFront(const bool& inFront);
	bool IsInFront() const;

	// Whether the sun's shadow map falls on it. Off for a surface that would only catch a thin, fussy sliver of shadow
	// (an outside wall under the eaves), which it's better without.
	Object* SetReceivesSunShadows(const bool& receives);
	bool ReceivesSunShadows() const;

	// Whether it gets an ink outline with cel shading (lit solid objects only). Off for the land and the like, whose
	// silhouette is a horizon rather than an edge.
	Object* SetOutlined(const bool& outlined);
	bool IsOutlined() const;

	// A tint alpha below 1 draws the object blended, after everything solid.
	bool IsTransparent() const;
private:
	uint32_t m_index;
	uint32_t m_modelIndex;
	uint32_t m_textureIndex;
	glm::vec4 m_tint = { 1.f, 1.f, 1.f, 1.f };
	float m_emissive = 0.f;
	bool m_visible = true;
	bool m_pickable = false;
	bool m_castsShadows = true;
	bool m_shadowOnly = false;
	bool m_merged = false;
	bool m_castsLampShadows = true;
	ObjectShading m_shading = ObjectShading::LIT;
	bool m_inFront = false;
	bool m_receivesSunShadows = true;
	bool m_outlined = true;
};

typedef std::shared_ptr<Object> pObject;