#include "ModelManager.h"
#include "../../Lordi.h"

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

	std::vector<Vertex> vertexData = {};
	std::vector<uint32_t> indexData = {};
	for (auto model : m_models)
	{
		auto vertices = model->GetVertices();

		m_verticesOffsets.push_back(static_cast<uint32_t>(vertexData.size()));

		vertexData.insert(vertexData.end(), vertices.begin(), vertices.end());

		auto indices = model->GetIndices();

		m_indicesOffsets.push_back(static_cast<uint32_t>(indexData.size()));

		indexData.insert(indexData.end(), indices.begin(), indices.end());

		m_indicesCounts.push_back(static_cast<uint32_t>(indices.size()));
	}

	vk::DeviceMemory vertexMemory, indexMemory;
	m_vertexBuffer = graphics->CreateBuffer(vertexData.size() * sizeof(Vertex), vk::BufferUsageFlagBits::eTransferDst | vk::BufferUsageFlagBits::eVertexBuffer,
		vk::MemoryPropertyFlagBits::eDeviceLocal, vertexMemory, true);
	graphics->CopyDataToBuffer(vertexData.data(), static_cast<vk::DeviceSize>(vertexData.size() * sizeof(Vertex)), m_vertexBuffer);

	m_indexBuffer = graphics->CreateBuffer(indexData.size() * sizeof(uint32_t), vk::BufferUsageFlagBits::eTransferDst | vk::BufferUsageFlagBits::eIndexBuffer,
		vk::MemoryPropertyFlagBits::eDeviceLocal, indexMemory, true);
	graphics->CopyDataToBuffer(indexData.data(), static_cast<vk::DeviceSize>(indexData.size() * sizeof(uint32_t)), m_indexBuffer);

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
}

pModel ModelManager::CreateModel(Model&& modelInfo)
{
	auto model = std::make_shared<Model>(std::move(modelInfo));
	AddModel(model);
	return model;
}
