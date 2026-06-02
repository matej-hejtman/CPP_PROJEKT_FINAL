#include "ParticleLife/Camera.hpp"

#include <GLFW/glfw3.h>
#include <algorithm>
#include <cmath>

namespace pl
{

    namespace
    {

        Vec3 add(Vec3 a, Vec3 b)
        {
            return Vec3{a.x + b.x, a.y + b.y, a.z + b.z};
        }

        Vec3 sub(Vec3 a, Vec3 b)
        {
            return Vec3{a.x - b.x, a.y - b.y, a.z - b.z};
        }

        Vec3 mul(Vec3 v, float s)
        {
            return Vec3{v.x * s, v.y * s, v.z * s};
        }

        float dot(Vec3 a, Vec3 b)
        {
            return a.x * b.x + a.y * b.y + a.z * b.z;
        }

        Vec3 cross(Vec3 a, Vec3 b)
        {
            return Vec3{
                a.y * b.z - a.z * b.y,
                a.z * b.x - a.x * b.z,
                a.x * b.y - a.y * b.x,
            };
        }

        Vec3 normalize(Vec3 v)
        {
            float len = std::sqrt(std::max(dot(v, v), 0.000001f));
            return Vec3{v.x / len, v.y / len, v.z / len};
        }

        // spocita smer pohledu z uhlu yaw a pitch
        // yaw = osa Y (doleva/doprava), pitch = osa X (nahoru/dolu)
        Vec3 forwardFromAngles(float yaw, float pitch)
        {
            return normalize(Vec3{
                std::cos(pitch) * std::sin(yaw),
                std::sin(pitch),
                std::cos(pitch) * std::cos(yaw),
            });
        }

    }

    Camera::Camera(float polomer_sveta)
        : pozice{0.0f, 0.0f, polomer_sveta * 2.3f},
          rychlost_pohybu(std::max(polomer_sveta * 0.75f, 8.0f)) {}

    void Camera::handleInput(GLFWwindow *okno, float dt, bool mys_chycena, bool klavesnice_chycena)
    {
        bool tahej = !mys_chycena &&
                     glfwGetMouseButton(okno, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS;

        double x = 0.0, y = 0.0;
        glfwGetCursorPos(okno, &x, &y);

        if (tahej && !tahani)
        {
            tahani = true;
            posledni_x = x;
            posledni_y = y;
        }
        else if (!tahej)
        {
            tahani = false;
        }

        if (tahani)
        {
            float dx = (float)(x - posledni_x);
            float dy = (float)(y - posledni_y);
            yaw += dx * 0.006f;
            pitch = std::clamp(pitch + dy * 0.006f, -1.45f, 1.45f);
            posledni_x = x;
            posledni_y = y;
        }

        Vec3 forward = forwardFromAngles(yaw, pitch);
        Vec3 right = normalize(cross(forward, Vec3{0.0f, 1.0f, 0.0f}));
        Vec3 up = Vec3{0.0f, 1.0f, 0.0f};

        if (klavesnice_chycena)
        {
            return;
        }

        float speed = rychlost_pohybu;
        if (glfwGetKey(okno, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS)
            speed *= 3.0f;
        if (glfwGetKey(okno, GLFW_KEY_LEFT_CONTROL) == GLFW_PRESS)
            speed *= 0.25f;

        Vec3 movement{};
        if (glfwGetKey(okno, GLFW_KEY_W) == GLFW_PRESS)
            movement = add(movement, forward);
        if (glfwGetKey(okno, GLFW_KEY_S) == GLFW_PRESS)
            movement = sub(movement, forward);
        if (glfwGetKey(okno, GLFW_KEY_D) == GLFW_PRESS)
            movement = add(movement, right);
        if (glfwGetKey(okno, GLFW_KEY_A) == GLFW_PRESS)
            movement = sub(movement, right);
        if (glfwGetKey(okno, GLFW_KEY_E) == GLFW_PRESS)
            movement = add(movement, up);
        if (glfwGetKey(okno, GLFW_KEY_Q) == GLFW_PRESS)
            movement = sub(movement, up);

        // normalizujeme aby diagonalni pohyb nebyl rychlejsi
        if (dot(movement, movement) > 0.0001f)
        {
            pozice = add(pozice, mul(normalize(movement), speed * dt));
        }
    }

    void Camera::onScroll(double yOffset)
    {
        // exponencialni zoom - linearne to bylo hrozne nepouzitelne
        float factor = std::pow(1.12f, (float)yOffset);
        rychlost_pohybu = std::clamp(rychlost_pohybu * factor, 1.0f, 800.0f);
    }

    Mat4 Camera::viewProjection(float aspect) const
    {
        Vec3 forward = forwardFromAngles(yaw, pitch);
        Vec3 target = add(pozice, forward);
        return multiply(
            perspective(60.0f * 3.1415926535f / 180.0f, aspect, 0.1f, 2000.0f),
            lookAt(pozice, target, Vec3{0.0f, 1.0f, 0.0f}));
    }

}