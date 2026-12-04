#pragma once

#include "../Graphics.h"

#include "Model.h"

#include <optional>

class ModelManager
{
	friend class Renderer;
	CLASS_SINGLETON_HEADER(ModelManager)
public:
	ModelManager();
	~ModelManager();
	void AddModel(const pModel& model);
	pModel CreateModel(const Model& modelInfo);
	// The same, the model's vertices and indices moved in rather than copied.
	pModel CreateModel(Model&& modelInfo);
	void CreateModels();
	uint32_t GetModelIndex(const std::string& modelName);
	uint32_t GetModelCount() const;
	// index as returned by Model::GetIndex (1-based); nullptr if out of range.
	pModel GetModel(const uint32_t& index) const;
	// The same without a reference count, for loops over every object: valid while the model is loaded.
	const Model* PeekModel(uint32_t index) const;
	std::vector<std::string> GetModelNames() const;

	// A model made while the game runs (other models' geometry merged into one, say), in buffers of its own filled now: its
	// index, used like any other's. Given back with ReleaseDynamicModel, its index is used again for the next one made.
	uint32_t CreateDynamicModel(const std::string& name, std::vector<Vertex> vertices, std::vector<uint32_t> indices);
	// The same, its outline normals (OutlineNormals) already worked out: they take a while for a big model, so they can be found
	// on another thread first.
	uint32_t CreateDynamicModel(const std::string& name, std::vector<Vertex> vertices, std::vector<uint32_t> indices, std::vector<uint32_t> outline);
	// For each vertex, the way an outline pushes it out: the normals of every vertex of the model at the same point
	// averaged, so a hard edge's corners all move the same way and the outline has no gaps. (Touches nothing else: safe on
	// any thread.)
	static std::vector<uint32_t> OutlineNormals(const std::vector<Vertex>& vertices);
	// Nothing may use it any more: its buffers are freed a few frames on, once the GPU's done drawing with them.
	void ReleaseDynamicModel(uint32_t index);
	// Once a frame (the renderer): frees what was released long enough ago.
	void CollectReleased();
	// At shutdown, the device idle: every dynamic model's buffers freed.
	void DestroyDynamicModels();
private:
	struct DynamicBuffers
	{
		vk::Buffer			vertexBuffer = {};
		vk::DeviceMemory	vertexMemory = {};
		vk::Buffer			indexBuffer = {};
		vk::DeviceMemory	indexMemory = {};
		vk::Buffer			outlineBuffer = {};
		vk::DeviceMemory	outlineMemory = {};
	};
	// A dynamic model's buffers (by model index, from 1), or nullptr for one in the shared buffers.
	const DynamicBuffers* DynamicOf(uint32_t index) const;
	void FreeBuffers(const DynamicBuffers& buffers);

	std::vector<pModel>						m_models = {};
	std::vector<std::optional<DynamicBuffers>>	m_dynamic = {};		// by model index - 1
	std::vector<uint32_t>					m_freeDynamic = {};	// released indices, to be used again
	std::vector<std::pair<DynamicBuffers, int>>	m_retired = {};		// released buffers, and frames till they're freed

	vk::Buffer								m_vertexBuffer;
	vk::Buffer								m_outlineNormalBuffer;	// four signed bytes for each vertex in m_vertexBuffer (OutlineNormals)
	std::vector<vk::DeviceSize>				m_verticesOffsets = {};

	vk::Buffer								m_indexBuffer;
	std::vector<uint32_t>					m_indicesOffsets = {};
	std::vector<uint32_t>					m_indicesCounts = {};
};