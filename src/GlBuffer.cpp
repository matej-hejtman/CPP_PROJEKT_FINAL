#include "ParticleLife/GlBuffer.hpp"

#include <utility>

namespace pl
{

    GlBuffer::GlBuffer()
    {
        glGenBuffers(1, &buffer_id);
    }

    GlBuffer::~GlBuffer()
    {
        if (buffer_id != 0)
        {
            glDeleteBuffers(1, &buffer_id);
        }
    }

    // move konstruktor - prevezmeme id a vynulujeme original aby nedoslo ke dvojimu delete
    GlBuffer::GlBuffer(GlBuffer &&other) noexcept
        : buffer_id(std::exchange(other.buffer_id, 0)),
          buffer_size(std::exchange(other.buffer_size, 0)) {}

    GlBuffer &GlBuffer::operator=(GlBuffer &&other) noexcept
    {
        if (this != &other)
        {
            if (buffer_id != 0)
            {
                glDeleteBuffers(1, &buffer_id);
            }
            buffer_id = std::exchange(other.buffer_id, 0);
            buffer_size = std::exchange(other.buffer_size, 0);
        }
        return *this;
    }

    void GlBuffer::allocate(GLsizeiptr size, const void *data, GLenum usage)
    {
        buffer_size = size;
        glBindBuffer(GL_SHADER_STORAGE_BUFFER, buffer_id);
        glBufferData(GL_SHADER_STORAGE_BUFFER, size, data, usage);
        glBindBuffer(GL_SHADER_STORAGE_BUFFER, 0);
    }

    void GlBuffer::update(GLintptr offset, GLsizeiptr size, const void *data)
    {
        glBindBuffer(GL_SHADER_STORAGE_BUFFER, buffer_id);
        glBufferSubData(GL_SHADER_STORAGE_BUFFER, offset, size, data);
        glBindBuffer(GL_SHADER_STORAGE_BUFFER, 0);
    }

    // bindBase se pouziva pro compute shadery - binding je slot v shaderu
    void GlBuffer::bindBase(GLenum target, GLuint binding) const
    {
        glBindBufferBase(target, binding, buffer_id);
    }

}