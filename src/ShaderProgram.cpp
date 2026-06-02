#include "ParticleLife/ShaderProgram.hpp"

#include <fstream>
#include <sstream>
#include <stdexcept>
#include <utility>
#include <vector>

namespace pl
{

    namespace
    {

        std::string readText(const std::filesystem::path &path)
        {
            std::ifstream input(path);
            if (!input)
            {
                throw std::runtime_error("nemuzu otevrit shader: " + path.string());
            }
            std::ostringstream ss;
            ss << input.rdbuf();
            return ss.str();
        }

        // AI pomohla s vkladanim prefixu - problem byl kdyz #version nebyl na zacatku
        // musime vlozit defines AZ za #version jinak to glsl kompilator odmitne
        GLuint compile(GLenum stage, const std::filesystem::path &path, std::string_view prefix = {})
        {
            std::string source = readText(path);

            if (!prefix.empty())
            {
                std::string version = "#version 430 core\n";
                if (source.rfind(version, 0) == 0)
                {
                    source.insert(version.size(), prefix);
                }
                else
                {
                    source.insert(0, std::string(prefix));
                }
            }

            const char *src_ptr = source.c_str();
            GLuint shader = glCreateShader(stage);
            glShaderSource(shader, 1, &src_ptr, nullptr);
            glCompileShader(shader);

            GLint ok = GL_FALSE;
            glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
            if (ok != GL_TRUE)
            {
                GLint length = 0;
                glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &length);
                std::string log((std::size_t)length, '\0');
                glGetShaderInfoLog(shader, length, nullptr, log.data());
                glDeleteShader(shader);
                throw std::runtime_error("shader compile selhal: " + path.string() + "\n" + log);
            }
            return shader;
        }

        GLuint link(const std::vector<GLuint> &shadery)
        {
            GLuint program = glCreateProgram();
            for (GLuint s : shadery)
            {
                glAttachShader(program, s);
            }
            glLinkProgram(program);

            GLint ok = GL_FALSE;
            glGetProgramiv(program, GL_LINK_STATUS, &ok);
            if (ok != GL_TRUE)
            {
                GLint length = 0;
                glGetProgramiv(program, GL_INFO_LOG_LENGTH, &length);
                std::string log((std::size_t)length, '\0');
                glGetProgramInfoLog(program, length, nullptr, log.data());
                glDeleteProgram(program);
                throw std::runtime_error("program link selhal:\n" + log);
            }

            // shadery uz nepotrebujeme, program si je zkopiroval
            for (GLuint s : shadery)
            {
                glDetachShader(program, s);
                glDeleteShader(s);
            }
            return program;
        }

    }

    ShaderProgram::~ShaderProgram()
    {
        if (prog_id != 0)
        {
            glDeleteProgram(prog_id);
        }
    }

    ShaderProgram::ShaderProgram(ShaderProgram &&other) noexcept
        : prog_id(std::exchange(other.prog_id, 0)) {}

    ShaderProgram &ShaderProgram::operator=(ShaderProgram &&other) noexcept
    {
        if (this != &other)
        {
            if (prog_id != 0)
            {
                glDeleteProgram(prog_id);
            }
            prog_id = std::exchange(other.prog_id, 0);
        }
        return *this;
    }

    ShaderProgram ShaderProgram::compute(const std::filesystem::path &path)
    {
        return ShaderProgram(link({compile(GL_COMPUTE_SHADER, path)}));
    }

    ShaderProgram ShaderProgram::compute(const std::filesystem::path &path, std::string_view defines)
    {
        return ShaderProgram(link({compile(GL_COMPUTE_SHADER, path, defines)}));
    }

    ShaderProgram ShaderProgram::graphics(const std::filesystem::path &vertPath,
                                          const std::filesystem::path &fragPath)
    {
        return ShaderProgram(link({compile(GL_VERTEX_SHADER, vertPath),
                                   compile(GL_FRAGMENT_SHADER, fragPath)}));
    }

    void ShaderProgram::use() const
    {
        glUseProgram(prog_id);
    }

    // cachujeme lokace aby se nevolalo glGetUniformLocation porad dokola - to je pomale
    GLint ShaderProgram::uniform(std::string_view name) const
    {
        std::string key(name);
        auto it = uniform_cache.find(key);
        if (it != uniform_cache.end())
        {
            return it->second;
        }
        GLint loc = glGetUniformLocation(prog_id, key.c_str());
        uniform_cache.emplace(key, loc);
        return loc;
    }

    void ShaderProgram::setInt(GLint location, GLint value) const
    {
        if (location >= 0)
            glUniform1i(location, value);
    }

    void ShaderProgram::setUInt(GLint location, GLuint value) const
    {
        if (location >= 0)
            glUniform1ui(location, value);
    }

    void ShaderProgram::setFloat(GLint location, GLfloat value) const
    {
        if (location >= 0)
            glUniform1f(location, value);
    }

    void ShaderProgram::setMat4(GLint location, const float *value) const
    {
        if (location >= 0)
            glUniformMatrix4fv(location, 1, GL_FALSE, value);
    }

    void ShaderProgram::setInt(std::string_view name, GLint value) const { setInt(uniform(name), value); }
    void ShaderProgram::setUInt(std::string_view name, GLuint value) const { setUInt(uniform(name), value); }
    void ShaderProgram::setFloat(std::string_view name, GLfloat value) const { setFloat(uniform(name), value); }
    void ShaderProgram::setMat4(std::string_view name, const float *v) const { setMat4(uniform(name), v); }

}
