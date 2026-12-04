#include "ModelManager.h"
#include "../../Lordi.h"

#include <unordered_map>

CLASS_SINGLETON_SOURCE(ModelManager)

ModelManager::ModelManager()
{

}

ModelManager::~ModelManager()
{

}

void ModelManager::AddModel(const pModel& model)
{
	m_models.push_back(model);
	model->SetIndex(static_cast<uint32_t>(m_models.size()));
}

pModel ModelManager::CreateModel(const Model& modelInfo)
{
	auto model = std::make_shared<Model>(modelInfo);
	AddModel(model);
	return model;
}

void ModelManager::CreateModels()
{
	LOG_INFO("Creating models...");
	auto graphics = Lordi::Get()->GetGraphics();

	// Where each model's geometry goes in the shared buffers, then the buffers made that size.
	size_t vertexCount = 0, indexCount = 0;
	for (const auto& model : m_models)
	{
		m_verticesOffsets.push_back(static_cast<uint32_t>(vertexCount));
		m_indicesOffsets.push_back(static_cast<uint32_t>(indexCount));
		m_indicesCounts.push_back(static_cast<uint32_t>(model->GetIndices().size()));
		vertexCount += model->GetVertices().size();
		indexCount += model->GetIndices().size();
	}
	const vk::BufferUsageFlags vertexUsage = vk::BufferUsageFlagBits::eTransferDst | vk::BufferUsageFlagBits::eVertexBuffer;
	vk::DeviceMemory vertexMemory, outlineMemory, indexMemory;
	m_vertexBuffer = graphics->CreateBuffer((std::max<size_t>)(vertexCount, 1) * sizeof(Vertex), vertexUsage, vk::MemoryPropertyFlagBits::eDeviceLocal, vertexMemory, true);
	m_outlineNormalBuffer = graphics->CreateBuffer((std::max<size_t>)(vertexCount, 1) * sizeof(uint32_t), vertexUsage, vk::MemoryPropertyFlagBits::eDeviceLocal, outlineMemory, true);
	m_indexBuffer = graphics->CreateBuffer((std::max<size_t>)(indexCount, 1) * sizeof(uint32_t), vk::BufferUsageFlagBits::eTransferDst | vk::BufferUsageFlagBits::eIndexBuffer,
		vk::MemoryPropertyFlagBits::eDeviceLocal, indexMemory, true);

	// Then filled a run of models at a time (up to about 32 MB of vertices), not gathered into one copy of the lot first;
	// and a model that asked to doesn't keep its own copy once it's on the GPU.
	constexpr size_t CHUNK_VERTICES = (32u << 20) / sizeof(Vertex);
	std::vector<Vertex> vertexChunk;
	std::vector<uint32_t> outlineChunk, indexChunk;
	size_t chunkFirstVertex = 0, chunkFirstIndex = 0;
	auto flush = [&] {
		if (!vertexChunk.empty())
		{
			graphics->CopyDataToBuffer(vertexChunk.data(), vertexChunk.size() * sizeof(Vertex), m_vertexBuffer, chunkFirstVertex * sizeof(Vertex));
			graphics->CopyDataToBuffer(outlineChunk.data(), outlineChunk.size() * sizeof(uint32_t), m_outlineNormalBuffer, chunkFirstVertex * sizeof(uint32_t));
		}
		if (!indexChunk.empty())
			graphics->CopyDataToBuffer(indexChunk.data(), indexChunk.size() * sizeof(uint32_t), m_indexBuffer, chunkFirstIndex * sizeof(uint32_t));
		chunkFirstVertex += vertexChunk.size();
		chunkFirstIndex += indexChunk.size();
		vertexChunk.clear();
		outlineChunk.clear();
		indexChunk.clear();
	};
	for (const auto& model : m_models)
	{
		const auto& vertices = model->GetVertices();
		vertexChunk.insert(vertexChunk.end(), vertices.begin(), vertices.end());
		auto outline = OutlineNormals(vertices);
		outlineChunk.insert(outlineChunk.end(), outline.begin(), outline.end());
		indexChunk.insert(indexChunk.end(), model->GetIndices().begin(), model->GetIndices().end());
		if (model->m_releaseAfterUpload)
		{
			std::vector<Vertex>().swap(model->m_vertices);
			std::vector<uint32_t>().swap(model->m_indices);
		}
		if (vertexChunk.size() >= CHUNK_VERTICES)
			flush();
	}
	flush();

	LOG_SUCCESS("Sucessfully created models!");
}

uint32_t ModelManager::GetModelIndex(const std::string& modelName)
{
	for (const auto& model : m_models)
		if (!model->m_name.compare(modelName))
			return model->GetIndex();

	throw std::runtime_error("Model not found!");
	return 0;
}

uint32_t ModelManager::GetModelCount() const
{
	return static_cast<uint32_t>(m_models.size());
}

pModel ModelManager::GetModel(const uint32_t& index) const
{
	if (index == 0 || index > m_models.size())
		return nullptr;
	return m_models[index - 1];
}

const Model* ModelManager::PeekModel(uint32_t index) const
{
	if (index == 0 || index > m_models.size())
		return nullptr;
	return m_models[index - 1].get();
}

std::vector<std::string> ModelManager::GetModelNames() const
{
	std::vector<std::string> names(m_models.size() + 1);
	names[0] = "None";
	for (uint32_t i = 0; i < m_models.size(); i++)
		names[i + 1] = m_models[i]->m_name;
	return names;
}

uint32_t ModelManager::CreateDynamicModel(const std::string& name, std::vector<Vertex> vertices, std::vector<uint32_t> indices)
{
	auto outline = OutlineNormals(vertices);
	return CreateDynamicModel(name, std::move(vertices), std::move(indices), std::move(outline));
}

uint32_t ModelManager::CreateDynamicModel(const std::string& name, std::vector<Vertex> vertices, std::vector<uint32_t> indices,
	std::vector<uint32_t> outline)
{
	auto graphics = Lordi::Get()->GetGraphics();
	DynamicBuffers buffers;
	const vk::DeviceSize vertexBytes = (std::max<size_t>)(vertices.size(), 1) * sizeof(Vertex);
	const vk::DeviceSize indexBytes = (std::max<size_t>)(indices.size(), 1) * sizeof(uint32_t);
	buffers.vertexBuffer = graphics->CreateBuffer(vertexBytes, vk::BufferUsageFlagBits::eTransferDst | vk::BufferUsageFlagBits::eVertexBuffer,
		vk::MemoryPropertyFlagBits::eDeviceLocal, buffers.vertexMemory);
	buffers.indexBuffer = graphics->CreateBuffer(indexBytes, vk::BufferUsageFlagBits::eTransferDst | vk::BufferUsageFlagBits::eIndexBuffer,
		vk::MemoryPropertyFlagBits::eDeviceLocal, buffers.indexMemory);
	if (!vertices.empty())
		graphics->CopyDataToBuffer(const_cast<Vertex*>(vertices.data()), vertices.size() * sizeof(Vertex), buffers.vertexBuffer);
	if (!indices.empty())
		graphics->CopyDataToBuffer(const_cast<uint32_t*>(indices.data()), indices.size() * sizeof(uint32_t), buffers.indexBuffer);
	if (outline.size() != vertices.size())
		outline = OutlineNormals(vertices);
	buffers.outlineBuffer = graphics->CreateBuffer((std::max<size_t>)(outline.size(), 1) * sizeof(uint32_t),
		vk::BufferUsageFlagBits::eTransferDst | vk::BufferUsageFlagBits::eVertexBuffer, vk::MemoryPropertyFlagBits::eDeviceLocal, buffers.outlineMemory);
	if (!outline.empty())
		graphics->CopyDataToBuffer(outline.data(), outline.size() * sizeof(uint32_t), buffers.outlineBuffer);

	const auto indexCount = static_cast<uint32_t>(indices.size());
	auto model = std::make_shared<Model>(name, std::move(vertices), std::move(indices));
	uint32_t index = 0;
	if (!m_freeDynamic.empty())
	{
		index = m_freeDynamic.back();
		m_freeDynamic.pop_back();
		m_models[index - 1] = model;
		model->SetIndex(index);
	}
	else
	{
		AddModel(model);
		index = model->GetIndex();
	}
	// (Its geometry starts at the start of its own buffers.)
	m_verticesOffsets.resize(m_models.size(), 0);
	m_indicesOffsets.resize(m_models.size(), 0);
	m_indicesCounts.resize(m_models.size(), 0);
	m_dynamic.resize(m_models.size());
	m_verticesOffsets[index - 1] = 0;
	m_indicesOffsets[index - 1] = 0;
	m_indicesCounts[index - 1] = indexCount;
	m_dynamic[index - 1] = buffers;
	return index;
}

void ModelManager::ReleaseDynamicModel(uint32_t index)
{
	if (index == 0 || index > m_dynamic.size() || !m_dynamic[index - 1])
		return;
	// (The frames in flight may still be drawing from them.)
	m_retired.push_back({ *m_dynamic[index - 1], 4 });
	m_dynamic[index - 1].reset();
	m_indicesCounts[index - 1] = 0;
	m_freeDynamic.push_back(index);
}

void ModelManager::CollectReleased()
{
	std::erase_if(m_retired, [&](auto& retired) {
		if (--retired.second > 0)
			return false;
		FreeBuffers(retired.first);
		return true;
	});
}

void ModelManager::DestroyDynamicModels()
{
	for (const auto& [buffers, frames] : m_retired)
		FreeBuffers(buffers);
	m_retired.clear();
	for (auto& buffers : m_dynamic)
		if (buffers)
		{
			FreeBuffers(*buffers);
			buffers.reset();
		}
}

const ModelManager::DynamicBuffers* ModelManager::DynamicOf(uint32_t index) const
{
	if (index == 0 || index > m_dynamic.size() || !m_dynamic[index - 1])
		return nullptr;
	return &*m_dynamic[index - 1];
}

void ModelManager::FreeBuffers(const DynamicBuffers& buffers)
{
	auto& device = Lordi::Get()->GetGraphics()->m_logicalDevice;
	device.destroyBuffer(buffers.vertexBuffer, nullptr);
	device.freeMemory(buffers.vertexMemory, nullptr);
	device.destroyBuffer(buffers.indexBuffer, nullptr);
	device.freeMemory(buffers.indexMemory, nullptr);
	device.destroyBuffer(buffers.outlineBuffer, nullptr);
	device.freeMemory(buffers.outlineMemory, nullptr);
}

std::vector<uint32_t> ModelManager::OutlineNormals(const std::vector<Vertex>& vertices)
{
	// Vertices at the same point (to a tenth of a millimetre) share one averaged normal.
	struct Key
	{
		int64_t x, y, z;
		bool operator==(const Key&) const = default;
	};
	struct KeyHash
	{
		size_t operator()(const Key& key) const
		{
			return static_cast<size_t>((key.x * 73856093) ^ (key.y * 19349663) ^ (key.z * 83492791));
		}
	};
	auto keyOf = [](const glm::vec3& p) {
		return Key { static_cast<int64_t>(std::llround(p.x * 1e4f)), static_cast<int64_t>(std::llround(p.y * 1e4f)), static_cast<int64_t>(std::llround(p.z * 1e4f)) };
	};
	std::unordered_map<Key, glm::vec3, KeyHash> sums;
	sums.reserve(vertices.size());
	for (const auto& vertex : vertices)
		sums[keyOf(vertex.position)] += vertex.normal;

	std::vector<uint32_t> normals(vertices.size());
	// (Packed four signed bytes to a normal, the fourth unused.)
	auto pack = [](const glm::vec3& n) {
		auto byte = [](float v) { return static_cast<uint32_t>(static_cast<uint8_t>(static_cast<int8_t>(std::lround(std::clamp(v, -1.f, 1.f) * 127.f)))); };
		return byte(n.x) | (byte(n.y) << 8) | (byte(n.z) << 16);
	};
	for (size_t i = 0; i < vertices.size(); i++)
	{
		glm::vec3 sum = sums[keyOf(vertices[i].position)];
		float length = glm::length(sum);
		// Where the normals there cancel out (the two faces of a thin panel), its own: a face's outline then falls
		// behind the face in front of it.
		normals[i] = pack(length > 0.3f ? sum / length : vertices[i].normal);
	}
	return normals;
}

pModel ModelManager::CreateModel(Model&& modelInfo)
{
	auto model = std::make_shared<Model>(std::move(modelInfo));
	AddModel(model);
	return model;
}
