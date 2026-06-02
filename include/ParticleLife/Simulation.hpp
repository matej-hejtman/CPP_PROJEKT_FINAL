#pragma once

#include "ParticleLife/Config.hpp"
#include "ParticleLife/GlBuffer.hpp"
#include "ParticleLife/ShaderProgram.hpp"

#include <array>
#include <cstdint>
#include <filesystem>
#include <vector>

namespace pl
{

    class Simulation
    {
    public:
        Simulation(const Config &config, const std::filesystem::path &shaderDir);
        ~Simulation();

        void reset(const Config &config);
        void markInteractionsDirty();
        void markSpeciesStyleDirty();
        void update(float dt, const Config &config);
        void render(const float *viewProjection, const Config &config, int width, int height);
        void randomize(Config &config);
        std::vector<float> particleData() const;
        void restoreParticleData(const Config &config, const std::vector<float> &data);

        float lastGpuMilliseconds() const { return posledni_gpu_ms; }

    private:
        // POZOR layout odpovida tomu co ocekava shader, nemenit poradi
        struct Particle
        {
            float px, py, pz, type;
            float vx, vy, vz, pad;
        };

        void uploadInteractions(const Config &config, float timeMs);
        void uploadSpeciesStyle(const Config &config);
        void createTimer();
        void cacheUniforms();

        // uniformy pro kazdy shader zvlast, neni to hezke ale lip se mi to hlida
        struct BuildGridUniforms
        {
            GLint particleCount = -1;
            GLint gridResolution = -1;
            GLint worldRadius = -1;
            GLint invWorldSize = -1;
        };

        struct SimUniforms
        {
            GLint particleCount = -1;
            GLint speciesCount = -1;
            GLint gridResolution = -1;
            GLint worldRadius = -1;
            GLint minRadius = -1;
            GLint maxRadius = -1;
            GLint maxRadius2 = -1;
            GLint minRadiusInv = -1;
            GLint radiusRangeInv = -1;
            GLint invWorldSize = -1;
            GLint reach = -1;
            GLint repulsionStrength = -1;
            GLint forceScale = -1;
            GLint damping = -1;
            GLint maxVelocity = -1;
            GLint enableVelocityClamp = -1;
            GLint boundaryBounce = -1;
            GLint useLeapfrog = -1;
            GLint usePerSpeciesRadius = -1;
            GLint pressureStrength = -1;
            GLint dt = -1;
        };

        struct RenderUniforms
        {
            GLint viewProjection = -1;
            GLint particleSize = -1;
            GLint viewportHeight = -1;
            GLint speciesCount = -1;
            GLint renderStride = -1;
        };

        struct TrailUniforms
        {
            GLint decay = -1;
            GLint screenTex = -1;
        };

        struct BloomUniforms
        {
            GLint threshold = -1;
            GLint strength = -1;
            GLint horizontal = -1;
            GLint image = -1;
            GLint bloom = -1;
            GLint chromaticAberration = -1;
            GLint vignetteStrength = -1;
            GLint vignetteRadius = -1;
        };

        void initTrailFbo(int width, int height);
        void destroyTrailFbo();
        void initBloomFbos(int width, int height);
        void destroyBloomFbos();

        void drawParticles(const float *viewProjection, const Config &config, int width, int height);
        GLuint renderSceneToTexture(const float *viewProjection, const Config &config, int width, int height);
        void runBloom(GLuint sceneTex, const Config &config, int width, int height);

        // shadery
        ShaderProgram buildGrid;
        ShaderProgram simulateBounded;
        ShaderProgram simulateWrap;
        ShaderProgram renderProgram;
        ShaderProgram trailBlit;
        ShaderProgram trailFade;
        ShaderProgram bloomExtract;
        ShaderProgram bloomBlur;
        ShaderProgram bloomComposite;

        // gpu buffery
        // double buffer: jeden se cte, do druheho shader zapisuje, pak se prohodi
        std::array<GlBuffer, 2> positionTypes; // double buffer
        std::array<GlBuffer, 2> velocities;
        std::array<GlBuffer, 2> accelerations;
        GlBuffer cellHeads;
        GlBuffer particleNext;
        GlBuffer touchedCells;
        GlBuffer touchedCount;
        GlBuffer interactions;
        GlBuffer speciesStyle;

        // uniformy
        BuildGridUniforms buildGridUniforms;
        SimUniforms boundedUniforms;
        SimUniforms wrapUniforms;
        RenderUniforms renderUniforms;
        TrailUniforms trailUniforms;
        BloomUniforms bloomUniforms;

        GLuint vao = 0;

        // trail framebuffer
        GLuint trailFbo = 0;
        GLuint trailTex = 0;
        int trailWidth = 0;
        int trailHeight = 0;

        // bloom framebuffery, potrebuju 2 pro ping-pong blur
        GLuint bloomFbo[2] = {};
        GLuint bloomTex[2] = {};
        int bloomWidth = 0;
        int bloomHeight = 0;

        std::array<GLuint, 2> timerQueries{};
        uint32_t timerIndex = 0;
        int readBuffer = 0;

        float posledni_gpu_ms = 0.0f;
        bool interactionsDirty = true;
        bool speciesStyleDirty = true;

        uint32_t allocatedParticles = 0;
        uint64_t allocatedCells = 0;

        // aktualni hodnoty pro gpu, prvni pulka sila a druha radiusy
        std::array<float, interactionMatrixSize * 2> evaluatedInteractions{};
        float simulationTimeMs = 0.0f;
    };

}
