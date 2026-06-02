#pragma once

#include "ParticleLife/Math.hpp"

struct GLFWwindow;

namespace pl
{

    // konecne funguje normalne, nezkouset menit yaw/pitch inicializaci
    class Camera
    {
    public:
        Camera(float polomer_sveta);

        void handleInput(GLFWwindow *okno, float dt, bool mys_chycena, bool klavesnice_chycena);
        void onScroll(double yOffset);
        Mat4 viewProjection(float aspect) const;

    private:
        Vec3 pozice{};
        float yaw = 3.1415926535f;
        float pitch = 0.0f;
        float rychlost_pohybu = 20.0f;

        bool tahani = false; // jestli uzivatel drzi mys a taha
        double posledni_x = 0.0;
        double posledni_y = 0.0;
    };

}
