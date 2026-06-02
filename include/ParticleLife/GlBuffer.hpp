#pragma once

#include <glad/glad.h>

namespace pl
{

    class GlBuffer
    {
    public:
        GlBuffer();
        ~GlBuffer();

        GlBuffer(const GlBuffer &) = delete;
        GlBuffer &operator=(const GlBuffer &) = delete;
        GlBuffer(GlBuffer &&other) noexcept;
        GlBuffer &operator=(GlBuffer &&other) noexcept;

        void allocate(GLsizeiptr size, const void *data, GLenum usage);
        void update(GLintptr offset, GLsizeiptr size, const void *data);
        void bindBase(GLenum target, GLuint binding) const;

        GLuint id() const { return buffer_id; }
        GLsizeiptr size() const { return buffer_size; }

    private:
        GLuint buffer_id = 0;
        GLsizeiptr buffer_size = 0;
    };

}
