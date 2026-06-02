#pragma once

#include <filesystem>
#include <glad/glad.h>
#include <string>
#include <string_view>
#include <unordered_map>

namespace pl
{

    class ShaderProgram
    {
    public:
        ShaderProgram() = default;
        ~ShaderProgram();

        ShaderProgram(const ShaderProgram &) = delete;
        ShaderProgram &operator=(const ShaderProgram &) = delete;
        ShaderProgram(ShaderProgram &&other) noexcept;
        ShaderProgram &operator=(ShaderProgram &&other) noexcept;

        // factory metody pro ruzne typy shaderu
        static ShaderProgram compute(const std::filesystem::path &path);
        static ShaderProgram compute(const std::filesystem::path &path, std::string_view defines);
        static ShaderProgram graphics(const std::filesystem::path &vertPath,
                                      const std::filesystem::path &fragPath);

        void use() const;
        GLint uniform(std::string_view name) const;

        // settery pro uniformy - oboji varianta, podle toho co je po ruce
        void setInt(GLint location, GLint value) const;
        void setUInt(GLint location, GLuint value) const;
        void setFloat(GLint location, GLfloat value) const;
        void setMat4(GLint location, const float *value) const;

        void setInt(std::string_view name, GLint value) const;
        void setUInt(std::string_view name, GLuint value) const;
        void setFloat(std::string_view name, GLfloat value) const;
        void setMat4(std::string_view name, const float *value) const;

        GLuint id() const { return prog_id; }

    private:
        ShaderProgram(GLuint id) : prog_id(id) {}

        GLuint prog_id = 0;
        mutable std::unordered_map<std::string, GLint> uniform_cache; // cache aby se nemuselo porad volat glGetUniformLocation
    };

}
