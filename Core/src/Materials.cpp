#include "ComponentBlobs.hpp"
#include "Materials.hpp"
#include "Scene.hpp"
#include <ranges>

namespace FlexKit
{	/************************************************************************************************/


	uint16_t MaterialComponentData::GetPropertyCount() const noexcept
	{
		return (uint16_t)propertyTable.size();
	}

	uint16_t MaterialComponentData::GetPropertyOffset(uint32_t idx) const noexcept
	{
		return propertyTable.Get<0>(idx);
	}

	size_t MaterialComponentData::GetPropertyByteSize(uint32_t idx) const noexcept
	{
		if (idx < propertyTable.size() - 1)
			return GetPropertyOffset(idx + 1) - GetPropertyOffset(idx);
		else if (idx == propertyTable.size() - 1)
			return propertyBuffer.ByteSize() - GetPropertyOffset(idx);
		else
			return 0;
	}

	PropertyByteSizeOffset	MaterialComponentData::GetPropertyByteSizeAndOffset(uint32_t idx) const noexcept
	{
		if (idx < propertyTable.size() - 1)
		{
			auto offset		= GetPropertyOffset(idx);
			auto byteSize	= (uint16_t)(GetPropertyOffset(idx + 1) - offset);

			return {
				.byteSize	= byteSize,
			    .byteOffset = offset, 
			};
		}
		else if (idx == propertyTable.size() - 1)
		{
			auto offset		= GetPropertyOffset(idx);
			return {
			    .byteSize	= (uint16_t)(propertyBuffer.ByteSize() - offset),
				.byteOffset = offset
			};
		}
		else
			return {
		        .byteSize = 0,
			    .byteOffset = 0,
		    };
	}

	uint32_t MaterialComponentData::GetPropertyID(uint32_t idx) const noexcept
	{
		return propertyTable.Get<1>(idx);
	}

	uint8_t MaterialComponentData::GetPropertyTypeIdx(uint32_t idx) const noexcept
	{
		return propertyTable.Get<2>(idx);
	}

	template<typename TY>
	constexpr uint32_t GetVariantID()
	{
		constexpr MaterialProperty::ValueVarient v{ std::decay_t<TY>{} };
		return v.index();
	}

	MaterialProperty MaterialComponentData::GetPropertyByIdx(uint32_t idx) const noexcept
	{
		const auto [size, offset] = GetPropertyByteSizeAndOffset(idx);
		auto typeIdx = GetPropertyTypeIdx(idx);
		auto id = GetPropertyID(idx);

		switch (typeIdx)
		{
		case GetVariantID<float>():
		{
			auto* v = reinterpret_cast<const float*>(propertyBuffer.data() + offset);

			return MaterialProperty(id, *v);
		}
		case GetVariantID<float2>():
		{
			auto* v = reinterpret_cast<const float2*>(propertyBuffer.data() + offset);

			return MaterialProperty(id, *v);
		}
		case GetVariantID<float3>():
		{
			auto* v = reinterpret_cast<const float3*>(propertyBuffer.data() + offset);

			return MaterialProperty(id, *v);
		}
		case GetVariantID<float4>():
		{
			auto* v = reinterpret_cast<const float4*>(propertyBuffer.data() + offset);

			return MaterialProperty(id, *v);
		}
		case GetVariantID<uint>():
		{
			auto* v = reinterpret_cast<const uint*>(propertyBuffer.data() + offset);

			return MaterialProperty(id, *v);
		}
		case GetVariantID<uint2>():
		{
			auto* v = reinterpret_cast<const uint2*>(propertyBuffer.data() + offset);

			return MaterialProperty(id, *v);
		}
		case GetVariantID<uint3>():
		{
			auto* v = reinterpret_cast<const uint3*>(propertyBuffer.data() + offset);

			return MaterialProperty(id, *v);
		}
		case GetVariantID<uint4>():
		{
			auto* v = reinterpret_cast<const uint4*>(propertyBuffer.data() + offset);

			return MaterialProperty(id, *v);
		}
		case GetVariantID<RGB>():
		{
			auto* v = reinterpret_cast<const RGB*>(propertyBuffer.data() + offset);

			return MaterialProperty(id, *v);
		}
		case GetVariantID<RGBA>():
		{
			auto* v = reinterpret_cast<const RGBA*>(propertyBuffer.data() + offset);

			return MaterialProperty(id, *v);
		}
		case GetVariantID<ResourceHandle>():
		{
			auto* v = reinterpret_cast<const ResourceHandle*>(propertyBuffer.data() + offset);

			return MaterialProperty(id, *v);
		}
		case GetVariantID<DescriptorRange>():
		{
			auto* v = reinterpret_cast<const DescriptorRange*>(propertyBuffer.data() + offset);

			return MaterialProperty(id, *v);
		}
		case GetVariantID<DevicePointer>():
		{
			auto* v = reinterpret_cast<const DevicePointer*>(propertyBuffer.data() + offset);

			return MaterialProperty(id, *v);
		}
		default:
			return {};
		}

		return {};
	}

	uint32_t MaterialComponentData::FindPropertyIdx(uint32_t ID) const noexcept
	{
		using PropertyID_itr = MaterialComponentData::PropertyID_itr;

		auto propertyIDs = PropertyIDSpan();

		PropertyID_citr prop = std::find_if(
				propertyIDs.begin(), 
				propertyIDs.end(),
				[&](const auto& prop) -> bool
				{
					auto&& [propID] = prop;
				    return propID == ID;
				}); 
	    
		return prop != propertyIDs.end() ?
			(uint32_t)(prop - propertyIDs.begin()) :
			(uint32_t)0xffffffff;
	}


	uint32_t MaterialComponentData::InsertProperty(uint32_t propertyID, const void* _ptr, uint32_t byteSize, uint8_t typeID) noexcept
	{
		if (auto idx = FindPropertyIdx(propertyID); idx != 0xffffffff)
		{
			auto [size, offset] = GetPropertyByteSizeAndOffset(idx);
			propertyBuffer.reserve_pow2(propertyBuffer.size() + byteSize);
			memcpy(propertyBuffer.data() + offset, _ptr, size);
			return idx;
		}
		else
		{
			auto byteOffset = (uint16_t)propertyBuffer.size();
			uint32_t newIdx = (uint32_t)propertyTable.size();

			propertyBuffer.reserve_pow2(propertyBuffer.size() + byteSize);
			propertyBuffer.resize(propertyBuffer.size() + byteSize);
			propertyTable.push_back(byteOffset, propertyID, typeID);
			memcpy(propertyBuffer.data() + byteOffset, _ptr, byteSize);
			return newIdx;
		}
	}

	bool MaterialComponentData::HasTexture(uint32_t tag) const noexcept
	{
		return std::ranges::find(textureAssets, tag) != textureAssets.end();
	}


	MaterialComponentData MaterialComponent::operator [](const MaterialHandle handle) const
	{
		if (handle == InvalidHandle)
			return { 0, InvalidHandle, InvalidHandle,{},{},{},{} };

		return entries[handles[handle]];
	}

	const MaterialComponentData& MaterialComponent::GetRef(const MaterialHandle handle) const
	{
		return entries[handles[handle]];
	}


	/************************************************************************************************/


	MaterialComponent::MaterialComponent(IRenderSystem& IN_renderSystem, iAllocator* IN_allocator, ITextureManager* IN_TSE) :
		textureManager	{ IN_TSE },
		renderSystem	{ IN_renderSystem },
		entries			{ IN_allocator },
		textures		{ IN_allocator },
		handles			{ IN_allocator },
		activePasses	{ IN_allocator },
		allocator		{ *IN_allocator }
	{
		entries.reserve(256);
	}


	/************************************************************************************************/


	MaterialComponent::~MaterialComponent() {}


	void MaterialComponent::FreeComponentView(void* _ptr) { static_cast<MaterialView*>(_ptr)->Release(); }


	/************************************************************************************************/


	MaterialHandle MaterialComponent::CreateMaterial(MaterialHandle IN_parent)
	{
		std::scoped_lock lock{ m };

		const auto handle = handles.GetNewHandle();
		const auto materialIdx = (index_t)entries.emplace_back(
			MaterialComponentData{
				.refCount		{ (uint32_t)0	},
				.handle			{ handle		},
				.parent			{ IN_parent		},
				.lastUsed		{ size_t(-1)	},
				.passes			{ allocator		},
				.textures		{ allocator		},
				.textureAssets	{ allocator		},
				.subMaterials	{ allocator		},
				.propertyTable	{ allocator		},
				.propertyBuffer	{ allocator		}});

		if (IN_parent != InvalidHandle)
			AddRef(IN_parent);

		handles[handle] = materialIdx;

		return handle;
	}


	/************************************************************************************************/


	void MaterialComponent::AddRef(MaterialHandle material) noexcept
	{
		if (material != InvalidHandle)
			std::atomic_ref(entries[handles[material]].refCount).fetch_add(1, std::memory_order_acq_rel);
	}


	/************************************************************************************************/


	void MaterialComponent::AddSubMaterial(MaterialHandle material, MaterialHandle subMaterial)
	{
		entries[handles[material]].subMaterials.push_back(subMaterial);
	}


	/************************************************************************************************/


	MaterialTextureEntry* MaterialComponent::_AddTextureAsset(GUID_t textureAsset, ReadContext& readContext, const bool loadLowest)
	{
		const auto [MIPCount, DDSTextureWH, format] = GetDDSInfo(textureAsset, readContext);
		const auto resourceStrID = GetResourceStringID(textureAsset);

		if (DDSTextureWH.Product() == 0)
			return nullptr;

		auto textureResource = renderSystem.CreateGPUResource(
			GPUResourceDesc::ShaderResource(
				DDSTextureWH,
				format,
				MIPCount,
				1,
				ResourceAllocationType::Tiled));

		renderSystem.SetDebugName(textureResource, "Virtual Texture");

		textureManager->BindAsset(textureAsset, textureResource);

		if (loadLowest)
			textureManager->LoadLowestLevel(textureResource, renderSystem.GetImmediateCopyQueue());

		const auto idx = textures.push_back({ 1, textureResource, textureAsset });

		return textures.begin() + idx;

		FK_ASSERT(0);
		return 0;
	}


	/************************************************************************************************/


	void MaterialComponent::_ReleaseTexture(MaterialTextureEntry* entry)
	{
		auto res = std::atomic_ref(entry->refCount).fetch_sub(1, std::memory_order_acq_rel);

		if (res == 1)
		{
			renderSystem.ReleaseResource(entry->texture);
			textures.remove_unstable(entry);
		}
	}


	/************************************************************************************************/


	MaterialTextureEntry* MaterialComponent::_FindTextureAsset(ResourceHandle resourceHandle)
	{
		return std::ranges::find_if(
			textures,
			[&](auto element)
			{
				return element.texture == resourceHandle;
			}
		);
	}

	MaterialTextureEntry* MaterialComponent::_FindTextureAsset(GUID_t textureAsset)
	{
		return std::ranges::find_if(
			textures,
			[&](auto element)
			{
				return	element.assetID != 0xfffffffffffffff &&
					element.assetID == textureAsset;
			}
		);
	}


	/************************************************************************************************/


	void MaterialComponent::ReleaseMaterial(MaterialHandle material)
	{
		if (material == InvalidHandle)
			return;

		const auto idx = handles[material];
		std::atomic_ref refCount{ entries[idx].refCount };

		if (refCount.load(std::memory_order_acquire) > 0)
			refCount.fetch_sub(1, std::memory_order_acq_rel);

		if (refCount.load(std::memory_order_acquire) == 0)
		{
			auto& material_ref = entries[idx];
			auto& textures = material_ref.textures;
			auto parent = material_ref.parent;

			FK_ASSERT(handles[material_ref.handle] == idx);

			if (parent != InvalidHandle)
				ReleaseMaterial(parent);

			for (auto& texture : textures)
				ReleaseTexture(texture);

			//const auto idx = handles[material];

			if (material_ref.textureDescriptors.size)
				renderSystem.ReleaseDescriptorRange(material_ref.textureDescriptors, material_ref.lastUsed);

			if (entries.size() > 1 && idx != entries.size() - 1)
			{
				entries[idx] = entries.back();
				handles[entries[idx].handle] = idx;
			}

			entries.pop_back();
			handles.RemoveHandle(material);
		}
	}


	/************************************************************************************************/


	void MaterialComponent::ReleaseTexture(ResourceHandle texture)
	{
		auto res = _FindTextureAsset(texture);

		if (res != std::end(textures))
			_ReleaseTexture(res);
	}


	/************************************************************************************************/


	MaterialHandle MaterialComponent::CloneMaterial(MaterialHandle sourceMaterial)
	{
		auto sourceIdx = handles[sourceMaterial];
		if (sourceIdx > entries.size())
			DebugBreak();

		const auto clone = (index_t)entries.push_back(entries[sourceIdx]);

		auto& material = entries[clone];
		material.refCount = 0;

		if (material.parent != InvalidHandle)
			AddRef(material.parent);

		const auto handle = handles.GetNewHandle();
		material.handle = handle;
		handles[handle] = clone;

		return handle;
	}


	/************************************************************************************************/


	void MaterialComponent::PushTexture(MaterialHandle material, GUID_t textureAsset, ReadContext& readContext, const bool loadLowest)
	{
		auto res = _FindTextureAsset(textureAsset);
		auto& material_ref = entries[handles[material]];

		if (res == std::end(textures))
		{
			auto assets = _AddTextureAsset(textureAsset, readContext, loadLowest);
			material_ref.textures.push_back(assets->texture);
			material_ref.textureAssets.push_back(textureAsset);
		}
		else
		{
			std::atomic_ref(res->refCount).fetch_add(1, std::memory_order_acq_rel);
			material_ref.textures.push_back(res->texture);
			material_ref.textureAssets.push_back(textureAsset);
		}
	}


	/************************************************************************************************/


	void MaterialComponent::PushTexture(MaterialHandle material, ResourceHandle texture)
	{
		auto res = _FindTextureAsset(texture);
		auto& material_ref = entries[handles[material]];

		if (res == std::end(textures))
			textures.push_back({ 1, texture, 0xffffffffffffffff });
		else
			std::atomic_ref(res->refCount).fetch_add(1, std::memory_order_acq_rel);

		material_ref.textures.push_back(texture);
		material_ref.textureAssets.push_back(res->assetID);
	}


	/************************************************************************************************/


	void MaterialComponent::RemoveTexture(MaterialHandle material, GUID_t guid)
	{
		auto& material_ref = entries[handles[material]];
		auto& textures = material_ref.textures;
		auto& textureTags = material_ref.textureAssets;

		auto res = _FindTextureAsset(guid);

		if (auto res2 = std::ranges::find(material_ref.textures, res->texture); res2 != material_ref.textures.end())
		{
			size_t idx = std::distance(textures.begin(), res2);

			textures.remove_stable(res2);
			textureTags.remove_stable(material_ref.textureAssets.begin() + idx);

			_ReleaseTexture(res);
		}
	}


	/************************************************************************************************/


	void MaterialComponent::RemoveTexture(MaterialHandle material, ResourceHandle resource)
	{
		auto& material_ref = entries[handles[material]];

		auto& textures = material_ref.textures;
		if (auto res = std::ranges::find(textures, resource); res != textures.end())
		{
			size_t idx = std::distance(textures.begin(), res);
			material_ref.textures.remove_stable(res);
			material_ref.textureAssets.remove_stable(material_ref.textureAssets.begin() + idx);

			ReleaseTexture(resource);
		}
	}


	/************************************************************************************************/


	void MaterialComponent::RemoveTextureAt(MaterialHandle material, int idx)
	{
		auto& material_ref = entries[handles[material]];
		const auto t = material_ref.textures[idx];

		material_ref.textures.remove_stable(material_ref.textures.begin() + idx);
		material_ref.textureAssets.remove_stable(material_ref.textureAssets.begin() + idx);
		ReleaseTexture(t);
	}


	/************************************************************************************************/


	void MaterialComponent::InsertTexture(MaterialHandle material, GUID_t guid, int I, ReadContext& readContext, const bool loadLowest)
	{
		auto asset = _FindTextureAsset(guid);

		if (asset == textures.end())
			asset = _AddTextureAsset(guid, readContext, loadLowest);
		else
			std::atomic_ref(asset->refCount).fetch_add(1, std::memory_order_acq_rel);

		auto& textures = entries[handles[material]].textures;
		auto& textureTags = entries[handles[material]].textureAssets;

		textures.insert(textures.begin() + I, asset->texture);
		textureTags.insert(textureTags.begin() + I, 0xffffffff);
	}


	/************************************************************************************************/


	void MaterialComponent::InsertTexture(MaterialHandle material, ResourceHandle resource, int I)
	{
		auto asset = _FindTextureAsset(resource);

		if (asset == textures.end())
			return;

		std::atomic_ref(asset->refCount).fetch_add(1, std::memory_order_acq_rel);

		auto& textures = entries[handles[material]].textures;
		auto& textureTags = entries[handles[material]].textureAssets;

		textures.insert(textures.begin() + I, asset->texture);
		textureTags.insert(textureTags.begin() + I, 0xffffffff);
	}


	/************************************************************************************************/


	MaterialComponent::MaterialView::MaterialView(GameObject& gameObject, MaterialHandle IN_handle) noexcept :
		handle{ GetComponent().CloneMaterial(IN_handle) }
	{
		GetComponent().AddRef(IN_handle);
		SetMaterialHandle(gameObject, handle);
	}

	MaterialComponent::MaterialView::MaterialView(GameObject& gameObject) noexcept : handle{ GetComponent().CreateMaterial() }
	{
		GetComponent().AddRef(handle);

		SetMaterialHandle(gameObject, handle);
	}

	/************************************************************************************************/


	void MaterialComponent::MaterialView::Release()
	{
		GetComponent().ReleaseMaterial(handle);
	}


	/************************************************************************************************/


	MaterialComponentData MaterialComponent::MaterialView::GetData() const
	{
		return GetComponent()[handle];
	}


	/************************************************************************************************/


	MaterialComponentData& MaterialComponent::MaterialView::GetData_ref()
	{
		auto& materials = GetComponent();
		auto idx = materials.handles[handle];
		return GetComponent().entries[idx];
	}


	/************************************************************************************************/


	bool MaterialComponent::MaterialView::Shared() const
	{
		const auto& material = GetComponent()[handle];
		auto& refCount_ref = const_cast<uint32_t&>(material.refCount);
		return std::atomic_ref(refCount_ref).load(std::memory_order_acquire) > 1;
	}


	/************************************************************************************************/


	void MaterialComponent::MaterialView::Add2Pass(const PassHandle ID)
	{
		GetComponent().Add2Pass(handle, ID);
	}


	/************************************************************************************************/


	Vector<PassHandle, 16, uint8_t> MaterialComponent::MaterialView::GetPasses() const
	{
		return GetComponent().GetPasses(handle);
	}


	/************************************************************************************************/


	uint32_t MaterialComponent::MaterialView::GetPropertyCount() const noexcept
	{
		const auto& material = GetComponent()[handle];
		return material.GetPropertyCount();
	}
	

	/************************************************************************************************/


	std::optional<MaterialProperty> MaterialComponent::MaterialView::GetPropertyByIndex(const uint32_t idx) const noexcept
	{
		auto& material = GetComponent().GetRef(handle);
		if (idx >= material.GetPropertyCount())
			return {};

		return material.GetPropertyByIdx(idx);
	}

	/************************************************************************************************/

	void MaterialComponent::MaterialView::PushTexture(GUID_t textureAsset, bool LoadLowest)
	{
		if (Shared())
		{
			auto newHandle = GetComponent().CloneMaterial(handle);
			GetComponent().ReleaseMaterial(handle);

			handle = newHandle;
		}

		ReadContext rdCtx{};
		GetComponent().PushTexture(handle, textureAsset, rdCtx, LoadLowest);
	}


	/************************************************************************************************/


	void MaterialComponent::MaterialView::PushTexture(ResourceHandle resource)
	{
		if (Shared())
		{
			auto newHandle = GetComponent().CloneMaterial(handle);
			GetComponent().ReleaseMaterial(handle);

			handle = newHandle;
		}

		ReadContext rdCtx{};
		GetComponent().PushTexture(handle, 0xfffffffffffffff, rdCtx);
	}


	/************************************************************************************************/


	void MaterialComponent::MaterialView::InsertTexture(GUID_t asset, int idx, ReadContext& readContext, const bool loadLowest)
	{
		if (Shared())
		{
			auto newHandle = GetComponent().CloneMaterial(handle);
			GetComponent().ReleaseMaterial(handle);

			handle = newHandle;
		}

		GetComponent().InsertTexture(handle, asset, idx, readContext, loadLowest);
	}


	/************************************************************************************************/


	void MaterialComponent::MaterialView::RemoveTextureAt(int idx)
	{
		if (Shared())
		{
			auto newHandle = GetComponent().CloneMaterial(handle);
			GetComponent().ReleaseMaterial(handle);

			handle = newHandle;
		}

		GetComponent().RemoveTextureAt(handle, idx);
	}


	/************************************************************************************************/


	void MaterialComponent::MaterialView::InsertTexture(ResourceHandle resource, int idx)
	{
		auto& materials = GetComponent();

		if (Shared())
		{
			auto newHandle = materials.CloneMaterial(handle);
			materials.ReleaseMaterial(handle);

			handle = newHandle;
		}

		materials.InsertTexture(handle, resource, idx);
	}


	/************************************************************************************************/


	void MaterialComponent::MaterialView::RemoveTexture(GUID_t asset)
	{
		auto& materials = GetComponent();

		auto res = std::ranges::find_if(
			GetComponent().textures,
			[&](auto& texture)
			{
				return texture.assetID == asset;
			});

		if (materials.textures.end() == res)
			return;

		if (Shared())
		{
			auto newHandle = materials.CloneMaterial(handle);
			materials.ReleaseMaterial(handle);

			handle = newHandle;
		}

		materials.RemoveTexture(handle, res->texture);
		materials.ReleaseTexture(res->texture);
	}


	/************************************************************************************************/


	void MaterialComponent::MaterialView::RemoveTexture(ResourceHandle resource)
	{
		auto& materials = GetComponent();

		if (Shared())
		{
			auto newHandle = materials.CloneMaterial(handle);
			materials.ReleaseMaterial(handle);

			handle = newHandle;
		}

		materials.ReleaseTexture(resource);
		materials.RemoveTexture(handle, resource);
	}

	/************************************************************************************************/


	std::span<const GUID_t> MaterialComponent::MaterialView::GetTextureAssets() const
	{
		return GetComponent()[handle].textureAssets;
	}


	/************************************************************************************************/


	DescriptorRange MaterialComponent::MaterialView::GetTextureDescriptors() const
	{
		return {};
	}
	

	/************************************************************************************************/


    void MaterialComponent::MaterialView::UpdateTextureDescriptors()
	{
	    
	}


	/************************************************************************************************/


	bool MaterialComponent::MaterialView::HasSubMaterials() const
	{
		return !GetComponent()[handle].subMaterials.empty();
	}


	/************************************************************************************************/


	std::span<const MaterialHandle>	MaterialComponent::MaterialView::GetSubMaterials() const
	{
		const auto& subMaterials = GetComponent()[handle].subMaterials;
		return std::span<const MaterialHandle>{ subMaterials.data(), subMaterials.size() };
	}


	/************************************************************************************************/


	MaterialHandle MaterialComponent::MaterialView::CreateSubMaterial()
	{
		auto& materials = GetComponent();

		if (Shared())
		{
			auto newHandle = GetComponent().CloneMaterial(handle);
			GetComponent().ReleaseMaterial(handle);

			handle = newHandle;
		}

		auto subMaterial = materials.CreateMaterial();
		materials.AddSubMaterial(handle, subMaterial);

		return subMaterial;
	}


	/************************************************************************************************/


	void MaterialComponent::AddComponentView(GameObject& gameObject, ValueMap userValues, const std::byte* buffer, const size_t bufferSize, iAllocator* allocator)
	{
		if (gameObject.hasView(MaterialComponentID))
			return;

		MaterialComponentBlob materialBlob;
		memcpy(&materialBlob, buffer, Min(sizeof(materialBlob), bufferSize));

		const static auto pbrMaterial = [&]() {
			auto newMaterial = CreateMaterial();

			Add2Pass(newMaterial, PassHandle{ GetCRCGUID(PBR_CLUSTERED_DEFERRED) });
			Add2Pass(newMaterial, PassHandle{ GetCRCGUID(VXGI_STATIC) });
			Add2Pass(newMaterial, PassHandle{ GetCRCGUID(SHADOWMAPPASS) });

			SetProperty(newMaterial, GetCRCGUID(PBR_ALBEDO),	DefaultAlbedo);
			SetProperty(newMaterial, GetCRCGUID(PBR_SPECULAR),	DefaultSpecular);

			return newMaterial;
		}();

		auto newMaterial	= CreateMaterial(pbrMaterial);
		auto rdCtx			= ReadContext{};
		
		const auto materialCount = materialBlob.materialCount;

		const char* cursor = (char*)(buffer + sizeof(materialBlob));

		auto LoadMaterial = 
		    [&](MaterialHandle handle)
		    {
			    if (cursor >= ((char*)buffer + materialBlob.header.blockSize))
				    return;

			    SubMaterialHeader header;
			    memcpy(&header, cursor, sizeof(header));
			    cursor += sizeof(header);

			    // Load Properties
			    const size_t propertyCount = header.propertyCount;
			    for (size_t itr = 0; itr < propertyCount; itr++)
			    {
				    uint8_t		typeID;
				    uint32_t	propertyID;
				    memcpy(&typeID,		cursor + 0, 1);
				    memcpy(&propertyID, cursor + 1, 4);

				    cursor += 5;

				    switch (typeID)
				    {
				    case MaterialPropertyBlobValueType::FLOAT:
				    {
					    float x;
					    memcpy(&x, cursor, 4);
					    cursor += 4;

					    SetProperty(handle, propertyID, x);
				    }	break;
				    case MaterialPropertyBlobValueType::FLOAT2:
				    {
					    float2 xy;
					    memcpy(&xy, cursor, 8);
					    SetProperty(handle, propertyID, xy);

					    cursor += 8;
				    }	break;
				    case MaterialPropertyBlobValueType::FLOAT3:
				    {
					    float3 xyz;
					    memcpy(&xyz, cursor, 12);
					    SetProperty(handle, propertyID, xyz);

					    cursor += 12;
				    }	break;
				    case MaterialPropertyBlobValueType::FLOAT4:
				    {
					    float4 xyzw;
					    memcpy(&xyzw, cursor, 16);
					    SetProperty(handle, propertyID, xyzw);

					    cursor += 16;
				    }	break;
				    case MaterialPropertyBlobValueType::UINT:
				    {
					    uint32_t x;
					    memcpy(&x, cursor, 4);
					    SetProperty(handle, propertyID, x);

					    cursor += 4;
				    }	break;
				    case MaterialPropertyBlobValueType::UINT2:
				    {
					    uint2 xy;
					    memcpy(&xy, cursor, 8);
					    SetProperty(handle, propertyID, xy);

					    cursor += 8;
				    }	break;
				    case MaterialPropertyBlobValueType::UINT3:
				    {
					    uint3 xyz;
					    memcpy(&xyz, cursor, 12);
					    SetProperty(handle, propertyID, xyz);

					    cursor += 12;
				    }	break;
				    case MaterialPropertyBlobValueType::UINT4:
				    {
					    uint4 xyzw;
					    memcpy(&xyzw, cursor, 16);
					    SetProperty(handle, propertyID, xyzw);

					    cursor += 16;
				    }	break;
				    }
			    }

			    // Load Textures
			    const size_t textureCount = header.textureCount;
			    for (size_t itr = 0; itr < textureCount; itr++)
			    {
				    struct {
					    uint64_t asset;
					    uint32_t tag;
				    } texture;
				    memcpy(&texture, cursor, sizeof(texture));

				    cursor += sizeof(texture);

				    PushTexture(handle, texture.asset, rdCtx, true);
			    }

			    UpdateTextureDescriptors(handle);
		    };

		if (materialCount > 1)
		{
			for (size_t itr = 0; itr < materialCount; itr++)
			{
				auto material = CreateMaterial(newMaterial);
				AddSubMaterial(newMaterial, material);

				LoadMaterial(material);
			}
		}
		else if (materialCount)
			LoadMaterial(newMaterial);

		gameObject.AddView<MaterialView>(newMaterial);
		SetMaterialHandle(gameObject, newMaterial);
	}


	/************************************************************************************************/


	void MaterialComponent::Add2Pass(MaterialHandle& material, const PassHandle ID)
	{
		if (std::atomic_ref(entries[handles[material]].refCount).load(std::memory_order_acquire) > 1)
		{
			auto newHandle = GetComponent().CloneMaterial(material);
			GetComponent().ReleaseMaterial(material);

			material = newHandle;
		}

		auto& passes = entries[handles[material]].passes;
		passes.emplace_back(ID);

		if (auto res = std::find(activePasses.begin(), activePasses.end(), ID); res == activePasses.end())
			activePasses.push_back(ID);
	}


	/************************************************************************************************/


	DescriptorRange	MaterialComponent::GetTextureDescriptors(MaterialHandle material)
	{
		if (material == InvalidHandle)
			return {};

		auto& materialData = entries[handles[material]];

		if (materialData.textureDescriptors.size == 0)
			UpdateTextureDescriptors(material);

		const uint64_t current = renderSystem.GetCurrentCounter();

		if(materialData.lastUsed < current)
			materialData.lastUsed = current;

		return materialData.textureDescriptors;
	}


	/************************************************************************************************/


	void MaterialComponent::UpdateTextureDescriptors(MaterialHandle material)
	{
		if (material == InvalidHandle)
			return;

		auto& materialData = entries[handles[material]];

		if (materialData.textureDescriptors.size)
			renderSystem.ReleaseDescriptorRange(materialData.textureDescriptors, renderSystem.GetCurrentCounter());

		auto textureCount		= materialData.textures.size();

		if (textureCount == 0)
			return;

		auto res				= renderSystem.CreateDescriptorRange(textureCount);
		FK_ASSERT(!res.has_value());

		auto& descriptorRange	= res.value();

		FK_ASSERT(res.has_value() == true, "Failed to allocate Descriptor Heap Range");

		for (size_t I = 0; I < textureCount; I++)
		{
			auto resource	= materialData.textures[I];
			renderSystem.CreateTextureView(resource, descriptorRange[I]);
		}

		materialData.textureDescriptors = descriptorRange;
	}


	/************************************************************************************************/


	Vector<PassHandle, 16, uint8_t> MaterialComponent::GetPasses(MaterialHandle material) const
	{
		Vector<PassHandle, 16, uint8_t> out{ &allocator };

		if (material == InvalidHandle)
			return out;

		auto& materialData = entries[handles[material]];

		if (materialData.parent != InvalidHandle)
			out = GetPasses(materialData.parent);

		if (materialData.passes.size())
			out += materialData.passes;

		return out;
	}


	/************************************************************************************************/


	Vector<PassHandle> MaterialComponent::GetActivePasses(iAllocator& tempAllocator) const
	{
		Vector<PassHandle> passes{ &tempAllocator };
		passes = activePasses;

		return passes;
	}


	/************************************************************************************************/

	
    bool MaterialComponent::HasTexture(MaterialHandle handle, const uint32_t id) const
	{
		const auto& material = entries[handles[handle]];

		return material.HasTexture(id);
	}


	/************************************************************************************************/


	void SetMaterialHandle(GameObject& go, MaterialHandle material) noexcept
	{
		Apply(
			go,
			[&](BrushView& brush)
			{
				brush.GetBrush().material = material;
			});
	}


	/************************************************************************************************/


	MaterialHandle GetMaterialHandle(GameObject& go) noexcept
	{
		return Apply(
			go,
			[&](MaterialView& material)
			{
				return material.handle;
			},
			[]() -> MaterialHandle
			{
				return InvalidHandle;
			});
	}


}   /************************************************************************************************/


/**********************************************************************

Copyright (c) 2015 - 2026 Robert May

Permission is hereby granted, free of charge, to any person obtaining a
copy of this software and associated documentation files (the "Software"),
to deal in the Software without restriction, including without limitation
the rights to use, copy, modify, merge, publish, distribute, sublicense,
and/or sell copies of the Software, and to permit persons to whom the
Software is furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included
in all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS
OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.
IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY
CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,
TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE
SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.

**********************************************************************/

