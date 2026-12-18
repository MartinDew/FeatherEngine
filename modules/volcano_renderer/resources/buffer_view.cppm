export module feather.volcano_renderer:buffer_view;

import feather.core;
import Vex;
import std;
import :base_types;
import :byte_utils;

export namespace feather {

template<class T>
class BufferView
{
    vex::Buffer buffer;
public:
    BufferView() = default;
    BufferView(const vex::Buffer& buffer)
        : buffer{buffer}
    {}
    operator vex::Buffer() { return buffer; }
    operator bool() const { return buffer.handle.IsValid(); }
    vex::Buffer& operator*() { return buffer; }
    vex::Buffer* operator->() { return &buffer; }

    const vex::Buffer& operator*() const { return buffer; }
    const vex::Buffer* operator->() const { return &buffer; }

    vex::BufferBinding GetCBV(u32 index = 0) const;
    vex::BufferBinding GetCBVChecked(u32 index = 0) const;
    vex::BufferBinding GetSRV(u32 offset = 0, std::optional<u32> elementCount = {}) const;
    vex::BufferBinding GetSRVChecked(u32 offset = 0, std::optional<u32> elementCount = {}) const;
    vex::BufferBinding GetUAV(u32 offset = 0, std::optional<u32> elementCount = {}) const;
    vex::BufferBinding GetUAVChecked(u32 offset = 0, std::optional<u32> elementCount = {}) const;
};

template<class T>
vex::BufferBinding BufferView<T>::GetCBV(u32 index) const
{
    fassert(buffer.handle.IsValid());
    fassert((buffer.desc.usage & vex::BufferUsage::ShaderReadUniform) != 0);
    return vex::BufferBinding::CreateUniform(buffer, SizeOf<T>() * index, SizeOf<T>());
}

template<class T>
vex::BufferBinding BufferView<T>::GetCBVChecked(u32 index) const
{
    if (!buffer.handle.IsValid())
    {
        return {};
    }
    return GetCBV(index);
}

template<class T>
vex::BufferBinding BufferView<T>::GetSRV(u32 offset, std::optional<u32> elementCount) const
{
    fassert(buffer.handle.IsValid());
    fassert((buffer.desc.usage & vex::BufferUsage::ShaderReadUniform) == 0);
    return vex::BufferBinding::CreateStructured(buffer, SizeOf<T>(), offset, elementCount);
}

template<class T>
vex::BufferBinding BufferView<T>::GetSRVChecked(u32 offset, std::optional<u32> elementCount) const
{
    if (!buffer.handle.IsValid())
    {
        return {};
    }
    return GetSRV(offset, elementCount);
}

template<class T>
vex::BufferBinding BufferView<T>::GetUAV(u32 offset, std::optional<u32> elementCount) const
{
    fassert(buffer.handle.IsValid());
    fassert((buffer.desc.usage & vex::BufferUsage::ShaderReadWrite) != 0);
    return vex::BufferBinding::CreateRWStructured(buffer, SizeOf<T>(), offset, elementCount);
}

template<class T>
vex::BufferBinding BufferView<T>::GetUAVChecked(u32 offset, std::optional<u32> elementCount) const
{
    if (!buffer.handle.IsValid())
    {
        return {};
    }
    return GetUAV(offset, elementCount);
}

}

