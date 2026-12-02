#include "Object.h"

Object::Object(const glm::vec3& position, const glm::quat& rotation, const glm::vec3& scale, const uint32_t& modelIndex, const uint32_t& textureIndex)
	: Entity(position, rotation, scale), m_index(0), m_textureIndex(textureIndex), m_modelIndex(modelIndex)
{

}

Object::~Object()
{

}
uint32_t Object::GetIndex() const
{
	return m_index;
}

void Object::SetModel(const uint32_t& modelIndex)
{
	if (modelIndex != m_modelIndex)
		Changed();
	m_modelIndex = modelIndex;
}

uint32_t Object::GetModelIndex() const
{
	return m_modelIndex;
}

void Object::SetTexture(const uint32_t& index)
{
	if (index != m_textureIndex)
		Changed();
	m_textureIndex = index;
}

uint32_t Object::GetTextureIndex() const
{
	return m_textureIndex;
}

Object* Object::SetTint(const glm::vec4& tint)
{
	if (tint != m_tint)
		Changed();
	m_tint = tint;
	return this;
}

glm::vec4 Object::GetTint() const
{
	return m_tint;
}

Object* Object::SetEmissive(const float& emissive)
{
	if (emissive != m_emissive)
		Changed();
	m_emissive = emissive;
	return this;
}

float Object::GetEmissive() const
{
	return m_emissive;
}

Object* Object::SetVisible(const bool& visible)
{
	if (visible != m_visible)
		Changed();
	m_visible = visible;
	return this;
}

bool Object::IsVisible() const
{
	return m_visible;
}

Object* Object::SetPickable(const bool& pickable)
{
	m_pickable = pickable;
	return this;
}

bool Object::IsPickable() const
{
	return m_pickable;
}

Object* Object::SetCastsShadows(const bool& castsShadows)
{
	if (castsShadows != m_castsShadows)
		Changed();
	m_castsShadows = castsShadows;
	return this;
}

bool Object::CastsShadows() const
{
	return m_castsShadows;
}

Object* Object::SetCastsLampShadows(const bool& castsLampShadows)
{
	if (castsLampShadows != m_castsLampShadows)
		Changed();
	m_castsLampShadows = castsLampShadows;
	return this;
}

bool Object::CastsLampShadows() const
{
	return m_castsLampShadows;
}

Object* Object::SetShading(const ObjectShading& shading)
{
	if (shading != m_shading)
		Changed();
	m_shading = shading;
	return this;
}

ObjectShading Object::GetShading() const
{
	return m_shading;
}

Object* Object::SetInFront(const bool& inFront)
{
	if (inFront != m_inFront)
		Changed();
	m_inFront = inFront;
	return this;
}

bool Object::IsInFront() const
{
	return m_inFront;
}

Object* Object::SetReceivesSunShadows(const bool& receives)
{
	if (receives != m_receivesSunShadows)
		Changed();
	m_receivesSunShadows = receives;
	return this;
}

bool Object::ReceivesSunShadows() const
{
	return m_receivesSunShadows;
}

Object* Object::SetOutlined(const bool& outlined)
{
	m_outlined = outlined;
	return this;
}

bool Object::IsOutlined() const
{
	return m_outlined;
}

bool Object::IsTransparent() const
{
	return m_tint.a < 0.999f;
}

Object* Object::SetShadowOnly(const bool& shadowOnly)
{
	if (shadowOnly != m_shadowOnly)
		Changed();
	m_shadowOnly = shadowOnly;
	return this;
}

bool Object::IsShadowOnly() const
{
	return m_shadowOnly;
}

Object* Object::SetMerged(const bool& merged)
{
	if (merged != m_merged)
		Changed();
	m_merged = merged;
	return this;
}

bool Object::IsMerged() const
{
	return m_merged;
}
