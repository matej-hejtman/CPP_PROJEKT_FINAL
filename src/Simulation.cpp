#include "ParticleLife/Simulation.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <random>
#include <stdexcept>
#include <vector>

namespace pl
{
    namespace
    {

        // binding pointy pro shadery
        constexpr GLuint particleBinding = 0;
        constexpr GLuint cellCountBinding = 1;
        constexpr GLuint bucketBinding = 6;
        constexpr GLuint interactionBinding = 3;
        constexpr GLuint speciesStyleBinding = 4;
        constexpr GLuint particleWriteBinding = 5;

        struct PositionType
        {
            float px, py, pz, type;
        };

        struct Velocity
        {
            float vx, vy, vz, pad;
        };

        GLuint groupsFor(std::uint64_t count, GLuint groupSize)
        {
            return (GLuint)((count + groupSize - 1) / groupSize);
        }

        std::uint64_t cellCount(const Config &config)
        {
            auto r = (std::uint64_t)config.gridResolution;
            return r * r * r;
        }

    }

    Simulation::Simulation(const Config &config, const std::filesystem::path &shaderDir)
        : buildGrid(ShaderProgram::compute(shaderDir / "build_grid.comp")),
          simulateBounded(ShaderProgram::compute(shaderDir / "simulate_bounded.comp")),
          simulateWrap(ShaderProgram::compute(shaderDir / "simulate_wrap.comp")),
          renderProgram(ShaderProgram::graphics(shaderDir / "particles.vert", shaderDir / "particles.frag")),
          trailBlit(ShaderProgram::graphics(shaderDir / "trail_blit.vert", shaderDir / "trail_blit.frag")),
          trailFade(ShaderProgram::graphics(shaderDir / "trail_blit.vert", shaderDir / "trail_fade.frag")),
          bloomExtract(ShaderProgram::graphics(shaderDir / "trail_blit.vert", shaderDir / "bloom_extract.frag")),
          bloomBlur(ShaderProgram::graphics(shaderDir / "trail_blit.vert", shaderDir / "bloom_blur.frag")),
          bloomComposite(ShaderProgram::graphics(shaderDir / "trail_blit.vert", shaderDir / "bloom_composite.frag"))
    {
        createTimer();
        cacheUniforms();
        glGenVertexArrays(1, &vao);
        reset(config);
    }

    Simulation::~Simulation()
    {
        destroyTrailFbo();
        destroyBloomFbos();
        if (timerQueries[0] != 0)
        {
            glDeleteQueries((GLsizei)timerQueries.size(), timerQueries.data());
        }
        if (vao != 0)
        {
            glDeleteVertexArrays(1, &vao);
        }
    }

    void Simulation::createTimer()
    {
        glGenQueries((GLsizei)timerQueries.size(), timerQueries.data());
    }

    // tohle je brutal, pro kazdy shader zvlast cachovat vsechny uniformy
    // AI pomohla s organizaci teto funkce - problem byl ze jsem mel uniformy
    // rozhazene po celem kodu a pak crashovalo pri zmene shaderu
    void Simulation::cacheUniforms()
    {
        buildGridUniforms.particleCount = buildGrid.uniform("uParticleCount");
        buildGridUniforms.gridResolution = buildGrid.uniform("uGridResolution");
        buildGridUniforms.worldRadius = buildGrid.uniform("uWorldRadius");
        buildGridUniforms.invWorldSize = buildGrid.uniform("uInvWorldSize");

        boundedUniforms.particleCount = simulateBounded.uniform("uParticleCount");
        boundedUniforms.speciesCount = simulateBounded.uniform("uSpeciesCount");
        boundedUniforms.gridResolution = simulateBounded.uniform("uGridResolution");
        boundedUniforms.worldRadius = simulateBounded.uniform("uWorldRadius");
        boundedUniforms.minRadius = simulateBounded.uniform("uMinRadius");
        boundedUniforms.maxRadius = simulateBounded.uniform("uMaxRadius");
        boundedUniforms.maxRadius2 = simulateBounded.uniform("uMaxRadius2");
        boundedUniforms.minRadiusInv = simulateBounded.uniform("uMinRadiusInv");
        boundedUniforms.radiusRangeInv = simulateBounded.uniform("uRadiusRangeInv");
        boundedUniforms.invWorldSize = simulateBounded.uniform("uInvWorldSize");
        boundedUniforms.reach = simulateBounded.uniform("uReach");
        boundedUniforms.repulsionStrength = simulateBounded.uniform("uRepulsionStrength");
        boundedUniforms.forceScale = simulateBounded.uniform("uForceScale");
        boundedUniforms.damping = simulateBounded.uniform("uDamping");
        boundedUniforms.maxVelocity = simulateBounded.uniform("uMaxVelocity");
        boundedUniforms.enableVelocityClamp = simulateBounded.uniform("uEnableVelocityClamp");
        boundedUniforms.boundaryBounce = simulateBounded.uniform("uBoundaryBounce");
        boundedUniforms.useLeapfrog = simulateBounded.uniform("uUseLeapfrog");
        boundedUniforms.usePerSpeciesRadius = simulateBounded.uniform("uUsePerSpeciesRadius");
        boundedUniforms.pressureStrength = simulateBounded.uniform("uPressureStrength");
        boundedUniforms.dt = simulateBounded.uniform("uDt");

        wrapUniforms.particleCount = simulateWrap.uniform("uParticleCount");
        wrapUniforms.speciesCount = simulateWrap.uniform("uSpeciesCount");
        wrapUniforms.gridResolution = simulateWrap.uniform("uGridResolution");
        wrapUniforms.worldRadius = simulateWrap.uniform("uWorldRadius");
        wrapUniforms.minRadius = simulateWrap.uniform("uMinRadius");
        wrapUniforms.maxRadius = simulateWrap.uniform("uMaxRadius");
        wrapUniforms.maxRadius2 = simulateWrap.uniform("uMaxRadius2");
        wrapUniforms.minRadiusInv = simulateWrap.uniform("uMinRadiusInv");
        wrapUniforms.radiusRangeInv = simulateWrap.uniform("uRadiusRangeInv");
        wrapUniforms.invWorldSize = simulateWrap.uniform("uInvWorldSize");
        wrapUniforms.reach = simulateWrap.uniform("uReach");
        wrapUniforms.repulsionStrength = simulateWrap.uniform("uRepulsionStrength");
        wrapUniforms.forceScale = simulateWrap.uniform("uForceScale");
        wrapUniforms.damping = simulateWrap.uniform("uDamping");
        wrapUniforms.maxVelocity = simulateWrap.uniform("uMaxVelocity");
        wrapUniforms.enableVelocityClamp = simulateWrap.uniform("uEnableVelocityClamp");
        wrapUniforms.boundaryBounce = simulateWrap.uniform("uBoundaryBounce");
        wrapUniforms.useLeapfrog = simulateWrap.uniform("uUseLeapfrog");
        wrapUniforms.usePerSpeciesRadius = simulateWrap.uniform("uUsePerSpeciesRadius");
        wrapUniforms.pressureStrength = simulateWrap.uniform("uPressureStrength");
        wrapUniforms.dt = simulateWrap.uniform("uDt");

        renderUniforms.viewProjection = renderProgram.uniform("uViewProjection");
        renderUniforms.particleSize = renderProgram.uniform("uParticleSize");
        renderUniforms.viewportHeight = renderProgram.uniform("uViewportHeight");
        renderUniforms.speciesCount = renderProgram.uniform("uSpeciesCount");
        renderUniforms.renderStride = renderProgram.uniform("uRenderStride");

        trailUniforms.decay = trailFade.uniform("uDecay");
        trailUniforms.screenTex = trailBlit.uniform("uScreenTex");

        bloomUniforms.threshold = bloomExtract.uniform("uThreshold");
        bloomUniforms.image = bloomExtract.uniform("uImage");
        bloomUniforms.horizontal = bloomBlur.uniform("uHorizontal");
        bloomUniforms.strength = bloomComposite.uniform("uStrength");
        bloomUniforms.bloom = bloomComposite.uniform("uBloom");
        bloomUniforms.chromaticAberration = bloomComposite.uniform("uChromaticAberration");
        bloomUniforms.vignetteStrength = bloomComposite.uniform("uVignetteStrength");
        bloomUniforms.vignetteRadius = bloomComposite.uniform("uVignetteRadius");
    }

    void Simulation::reset(const Config &config)
    {
        simulationTimeMs = 0.0f;

        // reset musi zahodit i postprocess textury
        // jinak trail drzi starou simulaci a po loadu presetu zustane duch na obrazovce
        destroyTrailFbo();
        destroyBloomFbos();

        auto cells = cellCount(config);
        // kazda bunka ma linked list castic, 32 je hruby odhad na kontrolu velikosti
        std::uint64_t maxParticles = cells * 32; // max ~32 particles per cell
        if (maxParticles > 100000000ull)
        {
            throw std::runtime_error("Grid je moc velka. Snizte gridResolution.");
        }

        std::mt19937 rng(config.seed);
        float spawnRadius = config.worldRadius * config.spawnRadiusScale;
        std::uniform_real_distribution<float> pos(-spawnRadius, spawnRadius);
        std::uniform_real_distribution<float> vel(-config.initialSpeed, config.initialSpeed);
        std::uniform_int_distribution<int> fallbackType(0, (int)(config.speciesCount - 1));

        // naplnit castice podle druhu, zbytek random
        std::vector<Particle> particles(config.particleCount);
        std::uint32_t cursor = 0;
        for (std::uint32_t species = 0; species < config.speciesCount && cursor < config.particleCount; ++species)
        {
            std::uint32_t count = std::min(config.speciesParticleCounts[species],
                                           config.particleCount - cursor);
            for (std::uint32_t i = 0; i < count; ++i)
            {
                particles[cursor++] = Particle{
                    pos(rng),
                    pos(rng),
                    pos(rng),
                    (float)species,
                    vel(rng),
                    vel(rng),
                    vel(rng),
                    0.0f,
                };
            }
        }
        while (cursor < config.particleCount)
        {
            particles[cursor++] = Particle{
                pos(rng),
                pos(rng),
                pos(rng),
                (float)fallbackType(rng),
                vel(rng),
                vel(rng),
                vel(rng),
                0.0f,
            };
        }
        // promichani pomaha aby druhy nebyly v bufferu po velkych blocich za sebou
        std::shuffle(particles.begin(), particles.end(), rng);

        std::vector<PositionType> posData(particles.size());
        std::vector<Velocity> velData(particles.size());
        std::vector<Velocity> accelData(particles.size());
        for (std::size_t i = 0; i < particles.size(); ++i)
        {
            const auto &p = particles[i];
            posData[i] = PositionType{p.px, p.py, p.pz, p.type};
            velData[i] = Velocity{p.vx, p.vy, p.vz, 0.0f};
            accelData[i] = Velocity{0.0f, 0.0f, 0.0f, 0.0f};
        }

        auto posBytes = (GLsizeiptr)(posData.size() * sizeof(PositionType));
        auto velBytes = (GLsizeiptr)(velData.size() * sizeof(Velocity));
        // nesahat na poradi techto allocate, buffery maji stejne bindingy jako shadery
        positionTypes[0].allocate(posBytes, posData.data(), GL_DYNAMIC_DRAW);
        positionTypes[1].allocate(posBytes, posData.data(), GL_DYNAMIC_DRAW);
        velocities[0].allocate(velBytes, velData.data(), GL_DYNAMIC_DRAW);
        velocities[1].allocate(velBytes, velData.data(), GL_DYNAMIC_DRAW);
        accelerations[0].allocate(velBytes, accelData.data(), GL_DYNAMIC_DRAW);
        accelerations[1].allocate(velBytes, accelData.data(), GL_DYNAMIC_DRAW);

        std::uint64_t cellBytes = cells * sizeof(GLuint);
        cellHeads.allocate((GLsizeiptr)cellBytes, nullptr, GL_DYNAMIC_DRAW);
        std::uint64_t particleNextBytes = config.particleCount * sizeof(GLuint);
        particleNext.allocate((GLsizeiptr)particleNextBytes, nullptr, GL_DYNAMIC_DRAW);
        std::uint64_t touchedBytes = cells * sizeof(GLuint);
        touchedCells.allocate((GLsizeiptr)touchedBytes, nullptr, GL_DYNAMIC_DRAW);
        touchedCount.allocate(sizeof(GLuint), nullptr, GL_DYNAMIC_DRAW);
        for (std::size_t i = 0; i < interactionMatrixSize; ++i)
        {
            evaluatedInteractions[i] = evaluateInteractionCurve(config, i, simulationTimeMs);
            evaluatedInteractions[interactionMatrixSize + i] = config.interactionRadii[i];
        }
        interactions.allocate((GLsizeiptr)(evaluatedInteractions.size() * sizeof(float)),
                              evaluatedInteractions.data(), GL_DYNAMIC_DRAW);

        // alpha pro neviditelne druhy se nastavi na 0
        std::array<float, 64> style = config.speciesColors;
        for (std::size_t i = 0; i < 16; ++i)
        {
            style[i * 4 + 3] = config.speciesVisible[i] != 0 ? config.particleAlpha : 0.0f;
        }
        speciesStyle.allocate((GLsizeiptr)(style.size() * sizeof(float)),
                              style.data(), GL_DYNAMIC_DRAW);

        readBuffer = 0;
        positionTypes[readBuffer].bindBase(GL_SHADER_STORAGE_BUFFER, particleBinding);
        positionTypes[1 - readBuffer].bindBase(GL_SHADER_STORAGE_BUFFER, particleWriteBinding);
        velocities[readBuffer].bindBase(GL_SHADER_STORAGE_BUFFER, 2);
        velocities[1 - readBuffer].bindBase(GL_SHADER_STORAGE_BUFFER, 7);
        accelerations[readBuffer].bindBase(GL_SHADER_STORAGE_BUFFER, 8);
        accelerations[1 - readBuffer].bindBase(GL_SHADER_STORAGE_BUFFER, 9);
        cellHeads.bindBase(GL_SHADER_STORAGE_BUFFER, cellCountBinding);
        particleNext.bindBase(GL_SHADER_STORAGE_BUFFER, bucketBinding);
        touchedCells.bindBase(GL_SHADER_STORAGE_BUFFER, 10);
        touchedCount.bindBase(GL_SHADER_STORAGE_BUFFER, 11);
        interactions.bindBase(GL_SHADER_STORAGE_BUFFER, interactionBinding);
        speciesStyle.bindBase(GL_SHADER_STORAGE_BUFFER, speciesStyleBinding);

        GLuint empty = 0xFFFFFFFFu;
        glBindBuffer(GL_SHADER_STORAGE_BUFFER, cellHeads.id());
        glClearBufferData(GL_SHADER_STORAGE_BUFFER, GL_R32UI, GL_RED_INTEGER, GL_UNSIGNED_INT, &empty);
        GLuint zero = 0;
        glBindBuffer(GL_SHADER_STORAGE_BUFFER, touchedCount.id());
        glClearBufferData(GL_SHADER_STORAGE_BUFFER, GL_R32UI, GL_RED_INTEGER, GL_UNSIGNED_INT, &zero);
        glBindBuffer(GL_SHADER_STORAGE_BUFFER, 0);

        allocatedParticles = config.particleCount;
        allocatedCells = cells;
        interactionsDirty = false;
        speciesStyleDirty = false;
    }

    void Simulation::uploadInteractions(const Config &config, float timeMs)
    {
        for (std::size_t i = 0; i < interactionMatrixSize; ++i)
        {
            evaluatedInteractions[i] = evaluateInteractionCurve(config, i, timeMs);
            evaluatedInteractions[interactionMatrixSize + i] = config.interactionRadii[i];
        }

        interactions.update(0, (GLsizeiptr)(evaluatedInteractions.size() * sizeof(float)),
                            evaluatedInteractions.data());
        interactionsDirty = false;
    }

    void Simulation::uploadSpeciesStyle(const Config &config)
    {
        std::array<float, 64> style = config.speciesColors;
        for (std::size_t i = 0; i < 16; ++i)
        {
            style[i * 4 + 3] = config.speciesVisible[i] != 0 ? config.particleAlpha : 0.0f;
        }
        speciesStyle.update(0, (GLsizeiptr)(style.size() * sizeof(float)), style.data());
        speciesStyleDirty = false;
    }

    void Simulation::markInteractionsDirty()
    {
        interactionsDirty = true;
    }

    void Simulation::markSpeciesStyleDirty()
    {
        speciesStyleDirty = true;
    }

    void Simulation::randomize(Config &config)
    {
        ++config.seed;
        randomizeInteractions(config);
        markInteractionsDirty();
    }

    std::vector<float> Simulation::particleData() const
    {
        if (allocatedParticles == 0)
        {
            return {};
        }
        std::size_t count = (std::size_t)allocatedParticles;
        std::vector<PositionType> posData(count);
        std::vector<Velocity> velData(count);
        std::vector<Particle> packed(count);
        std::size_t posBytes = count * sizeof(PositionType);
        std::size_t velBytes = count * sizeof(Velocity);
        std::vector<float> data(count * sizeof(Particle) / sizeof(float));

        // musime pockat na GPU nez cteme
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        glBindBuffer(GL_SHADER_STORAGE_BUFFER, positionTypes[readBuffer].id());
        glGetBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, (GLsizeiptr)posBytes, posData.data());
        glBindBuffer(GL_SHADER_STORAGE_BUFFER, velocities[readBuffer].id());
        glGetBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, (GLsizeiptr)velBytes, velData.data());
        glBindBuffer(GL_SHADER_STORAGE_BUFFER, 0);

        for (std::size_t i = 0; i < count; ++i)
        {
            packed[i] = Particle{
                posData[i].px,
                posData[i].py,
                posData[i].pz,
                posData[i].type,
                velData[i].vx,
                velData[i].vy,
                velData[i].vz,
                0.0f,
            };
        }
        std::memcpy(data.data(), packed.data(), data.size() * sizeof(float));
        return data;
    }

    void Simulation::restoreParticleData(const Config &config, const std::vector<float> &particleData)
    {
        std::size_t expectedFloats = (std::size_t)config.particleCount * sizeof(Particle) / sizeof(float);
        if (particleData.size() != expectedFloats)
        {
            throw std::runtime_error("Cannot restore session: particle data does not match config particleCount.");
        }

        reset(config);
        std::size_t count = (std::size_t)config.particleCount;
        std::vector<Particle> packed(count);
        std::memcpy(packed.data(), particleData.data(), particleData.size() * sizeof(float));

        std::vector<PositionType> posData(count);
        std::vector<Velocity> velData(count);
        std::vector<Velocity> accelData(count);
        for (std::size_t i = 0; i < count; ++i)
        {
            posData[i] = PositionType{packed[i].px, packed[i].py, packed[i].pz, packed[i].type};
            velData[i] = Velocity{packed[i].vx, packed[i].vy, packed[i].vz, 0.0f};
            accelData[i] = Velocity{0.0f, 0.0f, 0.0f, 0.0f};
        }

        auto posBytes = (GLsizeiptr)(posData.size() * sizeof(PositionType));
        auto velBytes = (GLsizeiptr)(velData.size() * sizeof(Velocity));
        readBuffer = 0;
        positionTypes[0].update(0, posBytes, posData.data());
        positionTypes[1].update(0, posBytes, posData.data());
        velocities[0].update(0, velBytes, velData.data());
        velocities[1].update(0, velBytes, velData.data());
        accelerations[0].update(0, velBytes, accelData.data());
        accelerations[1].update(0, velBytes, accelData.data());

        positionTypes[readBuffer].bindBase(GL_SHADER_STORAGE_BUFFER, particleBinding);
        positionTypes[1 - readBuffer].bindBase(GL_SHADER_STORAGE_BUFFER, particleWriteBinding);
        velocities[readBuffer].bindBase(GL_SHADER_STORAGE_BUFFER, 2);
        velocities[1 - readBuffer].bindBase(GL_SHADER_STORAGE_BUFFER, 7);
        accelerations[readBuffer].bindBase(GL_SHADER_STORAGE_BUFFER, 8);
        accelerations[1 - readBuffer].bindBase(GL_SHADER_STORAGE_BUFFER, 9);
    }

    void Simulation::update(float dt, const Config &config)
    {
        if (config.particleCount != allocatedParticles ||
            cellCount(config) != allocatedCells)
        {
            reset(config);
        }
        else
        {
            if (speciesStyleDirty)
            {
                uploadSpeciesStyle(config);
            }
        }

        positionTypes[readBuffer].bindBase(GL_SHADER_STORAGE_BUFFER, particleBinding);
        positionTypes[1 - readBuffer].bindBase(GL_SHADER_STORAGE_BUFFER, particleWriteBinding);

        // gpu timing - cteme vysledek z minuleho framu aby se neblokovalo
        GLuint query = 0;
        if (config.enableGpuTiming)
        {
            query = timerQueries[timerIndex];
            GLuint previousQuery = timerQueries[1u - timerIndex];
            GLuint previousAvailable = GL_FALSE;
            glGetQueryObjectuiv(previousQuery, GL_QUERY_RESULT_AVAILABLE, &previousAvailable);
            if (previousAvailable == GL_TRUE)
            {
                GLuint64 ns = 0;
                glGetQueryObjectui64v(previousQuery, GL_QUERY_RESULT, &ns);
                posledni_gpu_ms = (float)((double)ns / 1000000.0);
            }
            timerIndex = 1u - timerIndex;
            glBeginQuery(GL_TIME_ELAPSED, query);
        }

        // vymazat grid pred rebuild
        // jednodussi by bylo pocitat vsechny dvojice castic, ale to je O(n^2) a hned moc pomale
        GLuint empty = 0xFFFFFFFFu;
        glBindBuffer(GL_SHADER_STORAGE_BUFFER, cellHeads.id());
        glClearBufferData(GL_SHADER_STORAGE_BUFFER, GL_R32UI, GL_RED_INTEGER, GL_UNSIGNED_INT, &empty);
        GLuint zero = 0;
        glBindBuffer(GL_SHADER_STORAGE_BUFFER, touchedCount.id());
        glClearBufferData(GL_SHADER_STORAGE_BUFFER, GL_R32UI, GL_RED_INTEGER, GL_UNSIGNED_INT, &zero);
        glBindBuffer(GL_SHADER_STORAGE_BUFFER, 0);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);

        // prvni compute pass: postavi uniform grid pres atomic linked list
        buildGrid.use();
        buildGrid.setUInt(buildGridUniforms.particleCount, config.particleCount);
        buildGrid.setUInt(buildGridUniforms.gridResolution, config.gridResolution);
        buildGrid.setFloat(buildGridUniforms.worldRadius, config.worldRadius);
        buildGrid.setFloat(buildGridUniforms.invWorldSize, 1.0f / (config.worldRadius * 2.0f));
        glDispatchCompute(groupsFor(config.particleCount, 256), 1, 1);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);

        simulationTimeMs += dt * 1000.0f;
        uploadInteractions(config, simulationTimeMs);

        // druhy compute pass: samotna fyzika, vybrat spravny shader (wrap nebo bounded)
        ShaderProgram &simulate = config.wrapWorld ? simulateWrap : simulateBounded;
        SimUniforms &uniforms = config.wrapWorld ? wrapUniforms : boundedUniforms;

        simulate.use();
        simulate.setUInt(uniforms.particleCount, config.particleCount);
        simulate.setUInt(uniforms.speciesCount, config.speciesCount);
        simulate.setUInt(uniforms.gridResolution, config.gridResolution);

        // reach = kolik bunek musime prohledat, konecne funguje ach jo
        float cellSize = (config.worldRadius * 2.0f) / (float)config.gridResolution;
        int reach = std::min((int)std::ceil(config.maxRadius / cellSize),
                             (int)config.gridResolution - 1);
        if (config.neighborReachLimit > 0)
        {
            reach = std::min(reach, config.neighborReachLimit);
        }

        simulate.setFloat(uniforms.worldRadius, config.worldRadius);
        simulate.setFloat(uniforms.minRadius, config.minRadius);
        simulate.setFloat(uniforms.maxRadius, config.maxRadius);
        simulate.setFloat(uniforms.maxRadius2, config.maxRadius * config.maxRadius);
        simulate.setFloat(uniforms.minRadiusInv, 1.0f / std::max(config.minRadius, 0.000001f));
        simulate.setFloat(uniforms.radiusRangeInv, 1.0f / std::max(config.maxRadius - config.minRadius, 0.000001f));
        simulate.setFloat(uniforms.invWorldSize, 1.0f / (config.worldRadius * 2.0f));
        simulate.setInt(uniforms.reach, reach);
        simulate.setFloat(uniforms.repulsionStrength, config.repulsionStrength);
        simulate.setFloat(uniforms.forceScale, config.forceScale);
        simulate.setFloat(uniforms.damping, config.damping);
        simulate.setFloat(uniforms.maxVelocity, config.maxVelocity);
        simulate.setInt(uniforms.enableVelocityClamp, config.enableVelocityClamp ? 1 : 0);
        simulate.setFloat(uniforms.boundaryBounce, config.boundaryBounce);
        simulate.setInt(uniforms.useLeapfrog, config.enableLeapfrog ? 1 : 0);
        simulate.setInt(uniforms.usePerSpeciesRadius, config.usePerSpeciesRadius ? 1 : 0);
        simulate.setFloat(uniforms.pressureStrength, config.pressureStrength);
        simulate.setFloat(uniforms.dt, std::min(dt, 0.05f));
        glDispatchCompute(groupsFor(config.particleCount, 256), 1, 1);
        glMemoryBarrier(GL_VERTEX_ATTRIB_ARRAY_BARRIER_BIT | GL_SHADER_STORAGE_BARRIER_BIT);

        // swapnout read/write buffery, konecne tohle funguje stabilne
        readBuffer = 1 - readBuffer;
        positionTypes[readBuffer].bindBase(GL_SHADER_STORAGE_BUFFER, particleBinding);
        positionTypes[1 - readBuffer].bindBase(GL_SHADER_STORAGE_BUFFER, particleWriteBinding);
        velocities[readBuffer].bindBase(GL_SHADER_STORAGE_BUFFER, 2);
        velocities[1 - readBuffer].bindBase(GL_SHADER_STORAGE_BUFFER, 7);
        accelerations[readBuffer].bindBase(GL_SHADER_STORAGE_BUFFER, 8);
        accelerations[1 - readBuffer].bindBase(GL_SHADER_STORAGE_BUFFER, 9);

        if (config.enableGpuTiming)
        {
            glEndQuery(GL_TIME_ELAPSED);
        }
    }

    void Simulation::initTrailFbo(int width, int height)
    {
        destroyTrailFbo();
        trailWidth = width;
        trailHeight = height;
        glGenTextures(1, &trailTex);
        glBindTexture(GL_TEXTURE_2D, trailTex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, width, height, 0, GL_RGBA, GL_FLOAT, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glGenFramebuffers(1, &trailFbo);
        glBindFramebuffer(GL_FRAMEBUFFER, trailFbo);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, trailTex, 0);
        glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        {
            throw std::runtime_error("trail framebuffer neni kompletni");
        }
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
    }

    void Simulation::destroyTrailFbo()
    {
        if (trailFbo != 0)
        {
            glDeleteFramebuffers(1, &trailFbo);
            trailFbo = 0;
        }
        if (trailTex != 0)
        {
            glDeleteTextures(1, &trailTex);
            trailTex = 0;
        }
        trailWidth = 0;
        trailHeight = 0;
    }

    void Simulation::initBloomFbos(int width, int height)
    {
        destroyBloomFbos();
        bloomWidth = width;
        bloomHeight = height;
        glGenFramebuffers(2, bloomFbo);
        glGenTextures(2, bloomTex);
        for (int i = 0; i < 2; ++i)
        {
            glBindTexture(GL_TEXTURE_2D, bloomTex[i]);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, width, height, 0, GL_RGBA, GL_FLOAT, nullptr);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glBindFramebuffer(GL_FRAMEBUFFER, bloomFbo[i]);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, bloomTex[i], 0);
            if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
            {
                throw std::runtime_error("bloom framebuffer neni kompletni");
            }
        }
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
    }

    void Simulation::destroyBloomFbos()
    {
        if (bloomFbo[0] != 0 || bloomFbo[1] != 0)
        {
            glDeleteFramebuffers(2, bloomFbo);
            bloomFbo[0] = 0;
            bloomFbo[1] = 0;
        }
        if (bloomTex[0] != 0 || bloomTex[1] != 0)
        {
            glDeleteTextures(2, bloomTex);
            bloomTex[0] = 0;
            bloomTex[1] = 0;
        }
        bloomWidth = 0;
        bloomHeight = 0;
    }

    void Simulation::drawParticles(const float *viewProjection, const Config &config, int width, int height)
    {
        if (speciesStyleDirty)
        {
            uploadSpeciesStyle(config);
        }
        positionTypes[readBuffer].bindBase(GL_SHADER_STORAGE_BUFFER, particleBinding);

        glViewport(0, 0, width, height);
        glEnable(GL_PROGRAM_POINT_SIZE);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDisable(GL_DEPTH_TEST);

        renderProgram.use();
        renderProgram.setMat4(renderUniforms.viewProjection, viewProjection);
        renderProgram.setFloat(renderUniforms.particleSize, config.particleSize);
        renderProgram.setFloat(renderUniforms.viewportHeight, (float)height);
        renderProgram.setUInt(renderUniforms.speciesCount, config.speciesCount);

        std::uint32_t renderStride = (std::uint32_t)std::max(config.renderParticleStride, 1);
        auto renderCount = (GLsizei)((config.particleCount + renderStride - 1u) / renderStride);
        renderProgram.setUInt(renderUniforms.renderStride, renderStride);

        glBindVertexArray(vao);
        glDrawArrays(GL_POINTS, 0, renderCount);
        glBindVertexArray(0);
    }

    GLuint Simulation::renderSceneToTexture(const float *viewProjection, const Config &config, int width, int height)
    {
        if (trailFbo == 0 || width != trailWidth || height != trailHeight)
        {
            initTrailFbo(width, height);
        }

        glBindFramebuffer(GL_FRAMEBUFFER, trailFbo);
        glViewport(0, 0, width, height);

        if (config.trailDecay > 0.0f)
        {
            // fade stary obsah pred kreslenim novych castic
            glDisable(GL_DEPTH_TEST);
            glEnable(GL_BLEND);
            glBlendFunc(GL_ZERO, GL_ONE_MINUS_SRC_ALPHA);
            trailFade.use();
            trailFade.setFloat(trailUniforms.decay, config.trailDecay);
            glBindVertexArray(vao);
            glDrawArrays(GL_TRIANGLES, 0, 3);
            glBindVertexArray(0);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        }
        else
        {
            glClearColor(0.015f, 0.016f, 0.020f, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT);
        }

        drawParticles(viewProjection, config, width, height);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        return trailTex;
    }

    // bloom pass - extract, blur 2x, composite
    // boze tohle bylo pain, prvni pokus mel spatny blend mode a vsechno bylo preexponovany
    void Simulation::runBloom(GLuint sceneTexture, const Config &config, int width, int height)
    {
        if (bloomFbo[0] == 0 || width != bloomWidth || height != bloomHeight)
        {
            initBloomFbos(width, height);
        }

        glDisable(GL_BLEND);
        glDisable(GL_DEPTH_TEST);
        glActiveTexture(GL_TEXTURE0);

        // extract svetle casti
        glBindFramebuffer(GL_FRAMEBUFFER, bloomFbo[0]);
        glBindTexture(GL_TEXTURE_2D, sceneTexture);
        bloomExtract.use();
        bloomExtract.setInt(bloomUniforms.image, 0);
        bloomExtract.setFloat(bloomUniforms.threshold, config.bloomThreshold);
        glBindVertexArray(vao);
        glDrawArrays(GL_TRIANGLES, 0, 3);

        // horizontalni blur
        glBindFramebuffer(GL_FRAMEBUFFER, bloomFbo[1]);
        glBindTexture(GL_TEXTURE_2D, bloomTex[0]);
        bloomBlur.use();
        bloomBlur.setInt("uImage", 0);
        bloomBlur.setInt(bloomUniforms.horizontal, 1);
        glDrawArrays(GL_TRIANGLES, 0, 3);

        // vertikalni blur
        glBindFramebuffer(GL_FRAMEBUFFER, bloomFbo[0]);
        glBindTexture(GL_TEXTURE_2D, bloomTex[1]);
        bloomBlur.setInt(bloomUniforms.horizontal, 0);
        glDrawArrays(GL_TRIANGLES, 0, 3);

        // slozit dohromady
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, sceneTexture);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, bloomTex[0]);
        bloomComposite.use();
        bloomComposite.setInt("uImage", 0);
        bloomComposite.setInt(bloomUniforms.bloom, 1);
        bloomComposite.setFloat(bloomUniforms.strength, config.bloomStrength);
        bloomComposite.setFloat(bloomUniforms.chromaticAberration, config.chromaticAberration);
        bloomComposite.setFloat(bloomUniforms.vignetteStrength, config.vignetteStrength);
        bloomComposite.setFloat(bloomUniforms.vignetteRadius, config.vignetteRadius);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        glBindVertexArray(0);
        glActiveTexture(GL_TEXTURE0);
    }

    void Simulation::render(const float *viewProjection, const Config &config, int width, int height)
    {
        bool usePost = config.trailDecay > 0.0f || config.bloomStrength > 0.0f;
        if (usePost)
        {
            GLuint sceneTexture = renderSceneToTexture(viewProjection, config, width, height);
            if (config.bloomStrength > 0.0f)
            {
                runBloom(sceneTexture, config, width, height);
            }
            else
            {
                // jen blit, bez bloom
                glBindFramebuffer(GL_FRAMEBUFFER, 0);
                glViewport(0, 0, width, height);
                glDisable(GL_BLEND);
                glActiveTexture(GL_TEXTURE0);
                glBindTexture(GL_TEXTURE_2D, sceneTexture);
                trailBlit.use();
                trailBlit.setInt(trailUniforms.screenTex, 0);
                glBindVertexArray(vao);
                glDrawArrays(GL_TRIANGLES, 0, 3);
                glBindVertexArray(0);
            }
            return;
        }

        // bez post processingu - primo na screen
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glClearColor(0.015f, 0.016f, 0.020f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        drawParticles(viewProjection, config, width, height);
    }

}
