#pragma once

#include <array>
#include <cmath>

namespace pl
{

    struct Vec3
    {
        float x = 0.0f, y = 0.0f, z = 0.0f;
    };

    struct Mat4
    {
        std::array<float, 16> v{};

        const float *data() const { return v.data(); }
        float *data() { return v.data(); }
    };

    // AI pomohla - potreboval jsem pochopit jak sestavit view projection matrix
    // problem byl s transposicema, opengl ma column-major a ja to mel spatne
    Mat4 multiply(const Mat4 &a, const Mat4 &b);
    Mat4 perspective(float fovYRadians, float aspect, float nearPlane, float farPlane);
    Mat4 lookAt(Vec3 eye, Vec3 center, Vec3 up);

}
