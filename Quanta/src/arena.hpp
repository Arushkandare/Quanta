#pragma once
#include <iostream>
#include <cstddef>
#include <cstdlib>
#include <stdexcept>
using namespace std;

class ArenaAllocator {
public:
    explicit ArenaAllocator(size_t bytes)
        : m_size(bytes), m_used(0) {
        m_buffer = static_cast<std::byte*>(malloc(m_size));
        if (!m_buffer) {
            throw std::bad_alloc();
        }
        m_offset = m_buffer;
    }

    template<typename T>
    inline T* alloc() {
        constexpr size_t alignment = alignof(T);
        size_t space_needed = sizeof(T);
        
        // Align the offset
        size_t current_pos = m_offset - m_buffer;
        size_t aligned_pos = (current_pos + alignment - 1) & ~(alignment - 1);
        size_t total_needed = aligned_pos - current_pos + space_needed;
        
        if (m_used + total_needed > m_size) {
            throw std::bad_alloc();
        }
        
        m_offset = m_buffer + aligned_pos;
        void* result = m_offset;
        m_offset += space_needed;
        m_used += total_needed;
        
        return static_cast<T*>(result);
    }

    inline size_t bytes_used() const {
        return m_used;
    }

    inline size_t bytes_remaining() const {
        return m_size - m_used;
    }

    inline void reset() {
        m_offset = m_buffer;
        m_used = 0;
    }

    // Delete copy constructor and assignment operator
    ArenaAllocator(const ArenaAllocator& other) = delete;
    ArenaAllocator& operator=(const ArenaAllocator& other) = delete;

    // Move constructor and assignment operator
    ArenaAllocator(ArenaAllocator&& other) noexcept
        : m_size(other.m_size), m_buffer(other.m_buffer), 
          m_offset(other.m_offset), m_used(other.m_used) {
        other.m_buffer = nullptr;
        other.m_offset = nullptr;
        other.m_size = 0;
        other.m_used = 0;
    }

    ArenaAllocator& operator=(ArenaAllocator&& other) noexcept {
        if (this != &other) {
            free(m_buffer);
            
            m_size = other.m_size;
            m_buffer = other.m_buffer;
            m_offset = other.m_offset;
            m_used = other.m_used;
            
            other.m_buffer = nullptr;
            other.m_offset = nullptr;
            other.m_size = 0;
            other.m_used = 0;
        }
        return *this;
    }

    ~ArenaAllocator() {
        free(m_buffer);
    }

private:
    size_t m_size;
    std::byte* m_buffer;
    std::byte* m_offset;
    size_t m_used;
};