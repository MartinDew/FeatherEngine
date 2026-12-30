export module feather.volcano_renderer:free_list;

import std;
import feather.framework;
import :base_types;

export namespace feather
{

// Simple free-list index allocator
template <std::integral IndexT = u32>
struct FreeListAllocator
{
    FreeListAllocator(IndexT size = 0)
        : size{ size }
    {
        freeIndices.reserve(size);
        for (IndexT i = 0; i < size; ++i)
        {
            freeIndices.push_back(size - 1 - i);
        }
    }

    IndexT Allocate()
    {
        if (freeIndices.empty())
        {
            Resize(std::max<IndexT>(size * 2, 1));
        }

        IndexT idx = freeIndices.back();
        freeIndices.pop_back();
        return idx;
    }

    void DeallocateBatch(std::span<IndexT> indices)
    {
        if (!indices.empty())
        {
            freeIndices.insert(freeIndices.end(), indices.begin(), indices.end());
            std::sort(freeIndices.begin(), freeIndices.end(), std::greater{});
        }
    }

    void Deallocate(IndexT index)
    {
        freeIndices.push_back(index);
        std::sort(freeIndices.begin(), freeIndices.end(), std::greater{});
    }

    void Resize(IndexT newSize)
    {
        if (newSize == size)
        {
            return;
        }

        IndexT numNewIndices = newSize - size;
        freeIndices.reserve(freeIndices.size() + numNewIndices);

        // Add new indices
        for (IndexT i = size; i < newSize; ++i)
        {
            freeIndices.push_back(i);
        }

        // Re-sort to maintain largest-to-smallest order.
        std::sort(freeIndices.begin(), freeIndices.end(), std::greater{});

        // Remove invalid indices from free list
        auto firstElementTooBig = std::lower_bound(freeIndices.begin(), freeIndices.end(), newSize);
        auto freeListSize = std::distance(freeIndices.begin(), firstElementTooBig);
        freeIndices.resize(freeListSize);

        size = newSize;
    }

    IndexT size;
    std::vector<IndexT> freeIndices;
};

// Free list implementation allowing for allocating and deallocating elements. Handles also store generations, to avoid
// cases of use-after-free.
template <class T, std::integral IndexT = uint32_t>
class FreeList
{
public:
    FreeList(IndexT size = 0)
        : values(size)
        , allocator(size)
    {
    }

    T& operator[](IndexT idx)
    {
        fassert(IsValid(idx), std::format("Invalid handle passed to freelist: {}", idx));
        fassert(values[idx].has_value(), std::format("Invalid handle passed to freelist: {}", idx));
        return *values[idx];
    }

    const T& operator[](IndexT idx) const
    {
        fassert(IsValid(idx), std::format("Invalid handle passed to freelist: {}", idx));
        fassert(values[idx].has_value(), std::format("Invalid handle passed to freelist: {}", idx));
        return *values[idx];
    }

    bool IsValid(IndexT idx) const
    {
        return idx < values.size() && values[idx].has_value();
    }

    IndexT AllocateElement(T elem = {})
    {
        if (allocator.freeIndices.empty())
        {
            Resize(std::max<IndexT>(static_cast<IndexT>(values.size()) * 2, 1));
        }

        IndexT idx = allocator.Allocate();
        fassert(!values[idx].has_value(),
                   "Error: freelist free slot and values do not match up, trying to create an element in a slot which "
                   "already contains a valid element.");
        values[idx].emplace(std::move(elem));

        return idx;
    }

    template<class ...Args>
    IndexT EmplaceElement(Args... args)
    {
        if (allocator.freeIndices.empty())
        {
            Resize(std::max<IndexT>(static_cast<IndexT>(values.size()) * 2, 1));
        }

        IndexT idx = allocator.Allocate();
        fassert(!values[idx].has_value(),
                   "Error: freelist free slot and values do not match up, trying to create an element in a slot which "
                   "already contains a valid element.");
        values[idx].emplace(std::forward<Args>(args)...);

        return idx;
    }

    void FreeElementBatch(std::span<IndexT> elements)
    {
        std::vector<IndexT> indices;
        indices.reserve(elements.size());
        for (IndexT idx : elements)
        {
            fassert(values[idx].has_value(), "Error: trying to free an element which does not exist.");
            values[idx].reset();
            indices.push_back(idx);
        }
        allocator.DeallocateBatch(indices);
    }

    // Removes an element and destroys it.
    void FreeElement(IndexT idx)
    {
        fassert(values[idx].has_value(), "Error: trying to free an element which does not exist.");
        values[idx].reset();
        allocator.Deallocate(idx);
    }

    // Extracts an element, removing it from the freelist without destroying it.
    std::optional<T> ExtractElement(IndexT idx)
    {
        allocator.Deallocate(idx);
        fassert(values[idx].has_value(), "Error: trying to extract an element which does not exist.");
        return std::exchange(values[idx], std::nullopt);
    }

    IndexT Count() const
    {
        return allocator.size - allocator.freeIndices.size();
    }

    IndexT MaxAllocatedValue()
    {
        return allocator.size;
    }

    void Resize(IndexT newSize)
    {
        allocator.Resize(newSize);
        values.resize(newSize);
    }

    void Clear()
    {
        Resize(0);
    }

    // This iterator will skip over elements in values which have not been initialized.
    template <bool IsConst>
    class Iterator
    {
        using ListType = std::conditional_t<IsConst, const FreeList, FreeList>;
        using ValueType = std::conditional_t<IsConst, const T, T>;

    public:
        using iterator_category = std::forward_iterator_tag;
    	using iterator_concept = std::forward_iterator_tag;
        using value_type = T;
        using difference_type = std::ptrdiff_t;
        using pointer = ValueType*;
        using reference = ValueType&;

        Iterator(ListType* list, u32 index)
            : list(list)
            , index(index)
        {
            SkipEmpty();
        }

        // Allows us to access the handle from the iterator.
        IndexT GetIndex() const
        {
            return index;
        }

        reference operator*() const
        {
            return *list->values[index];
        }
        pointer operator->() const
        {
            return &(*list->values[index]);
        }

        Iterator& operator++()
        {
            ++index;
            SkipEmpty();
            return *this;
        }

        bool operator==(const Iterator& other) const
        {
            return index == other.index;
        }

    private:
        void SkipEmpty()
        {
            while (index < list->values.size() && !list->values[index].has_value())
                ++index;
        }

        ListType* list;
        IndexT index;
    };

    using iterator = Iterator<false>;
    using const_iterator = Iterator<true>;

    // Iterator interface
    iterator begin()
    {
        return iterator(this, 0);
    }
    iterator end()
    {
        return iterator(this, static_cast<IndexT>(values.size()));
    }
    const_iterator begin() const
    {
        return const_iterator(this, 0);
    }
    const_iterator end() const
    {
        return const_iterator(this, static_cast<IndexT>(values.size()));
    }

private:
    std::vector<std::optional<T>> values;
    FreeListAllocator<IndexT> allocator;
};

}
