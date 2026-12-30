// src/gta/native_ring_buffer.cpp
//
// NovaMenuFramework — Ring buffer stub for linking.
//
// The implementation is entirely in the header as a template class.

#include "nova/gta/native_ring_buffer.hpp"

namespace nova::gta {

// Explicit instantiation for default capacity to support external linkage.
template class NativeRingBuffer<1024>;

} // namespace nova::gta
