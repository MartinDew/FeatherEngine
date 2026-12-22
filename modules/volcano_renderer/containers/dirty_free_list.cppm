export module feather.volcano_renderer:dirty_free_list;

import std;
import feather.framework;
import :free_list;

export namespace feather
{

template<class T, std::integral IndexT = u32>
class DirtyFreeList : public FreeList<T, IndexT>
{
	using Super = FreeList<T, IndexT>;
	std::vector<IndexT> dirtyList;
public:
	void DirtyElement(IndexT index)
	{
		fassert(Super::IsValid(index), "Cannot dirty unallocated value");
		auto it = std::lower_bound(dirtyList.begin(), dirtyList.end(), index);
		if (it == dirtyList.end() || *it != index)
			dirtyList.insert(it, index);
	}

	std::span<IndexT> GetDirtyIndices()
	{
		return dirtyList;
	}

	[[nodiscard]] bool HasDirtyElements() const
	{
		return !dirtyList.empty();
	}

	void ClearDirtyList()
	{
		dirtyList.clear();
	}

	template<class ...Args>
	IndexT EmplaceElement(Args... args)
	{
		IndexT index = Super::EmplaceElement(std::forward<Args>(args)...);
		DirtyElement(index);
		return index;
	}

	IndexT AllocateElement(T element = {})
	{
		IndexT index = Super::AllocateElement(std::move(element));
		DirtyElement(index);
		return index;
	}

	void FreeElement(IndexT index)
	{
		Super::FreeElement(index);
		auto it = std::ranges::find(dirtyList, index);
		if (it != dirtyList.end())
			dirtyList.erase(it);
	}

	void Resize(IndexT newSize)
	{
		Super::Resize(newSize);
		std::erase_if(dirtyList, [&](IndexT dirtyIndex) { return dirtyIndex >= newSize; });
	}
};

}
