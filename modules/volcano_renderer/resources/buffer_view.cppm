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

    vex::BufferBinding get_cbv(u32 index = 0) const;
    vex::BufferBinding get_cbv_checked(u32 index = 0) const;
    vex::BufferBinding get_srv(u32 offset = 0, std::optional<u32> elementCount = {}) const;
    vex::BufferBinding get_srv_checked(u32 offset = 0, std::optional<u32> elementCount = {}) const;
    vex::BufferBinding get_uav(u32 offset = 0, std::optional<u32> elementCount = {}) const;
    vex::BufferBinding get_uav_checked(u32 offset = 0, std::optional<u32> elementCount = {}) const;

	u32 get_element_count() const;
};

template<class T>
vex::BufferBinding BufferView<T>::get_cbv(u32 index) const
{
    fassert(buffer.handle.IsValid());
    fassert((buffer.desc.usage & vex::BufferUsage::ShaderReadUniform) != 0);
    return vex::BufferBinding::CreateUniform(buffer, byte_utils::size_of<T>() * index, byte_utils::size_of<T>());
}

template<class T>
vex::BufferBinding BufferView<T>::get_cbv_checked(u32 index) const
{
    if (!buffer.handle.IsValid())
    {
        return {};
    }
    return get_cbv(index);
}

template<class T>
vex::BufferBinding BufferView<T>::get_srv(u32 offset, std::optional<u32> elementCount) const
{
    fassert(buffer.handle.IsValid());
    fassert((buffer.desc.usage & vex::BufferUsage::ShaderReadUniform) == 0);
    return vex::BufferBinding::CreateStructured(buffer, byte_utils::size_of<T>(), offset, elementCount);
}

template<class T>
vex::BufferBinding BufferView<T>::get_srv_checked(u32 offset, std::optional<u32> elementCount) const
{
    if (!buffer.handle.IsValid())
    {
        return {};
    }
    return get_srv(offset, elementCount);
}

template<class T>
vex::BufferBinding BufferView<T>::get_uav(u32 offset, std::optional<u32> elementCount) const
{
    fassert(buffer.handle.IsValid());
    fassert((buffer.desc.usage & vex::BufferUsage::ShaderReadWrite) != 0);
    return vex::BufferBinding::CreateRWStructured(buffer, byte_utils::size_of<T>(), offset, elementCount);
}

template<class T>
vex::BufferBinding BufferView<T>::get_uav_checked(u32 offset, std::optional<u32> elementCount) const
{
    if (!buffer.handle.IsValid())
    {
        return {};
    }
    return get_uav(offset, elementCount);
}

template <class T>
u32 BufferView<T>::get_element_count() const
{
	return buffer.desc.byteSize / sizeof(T);
}

}

