#pragma once

#include "Scene.h"

#include <random>

class Camera {
public:
    Camera(const Vec3& position, const Vec3& target, float fieldOfView);
    Vec3 direction(float x, float y, int width, int height) const;
    const Vec3& getPosition() const;

private:
    Vec3 position;
    Vec3 forward;
    Vec3 right;
    Vec3 up;
    float halfHeight;
};

class Renderer {
public:
    Renderer(const Scene& scene, const std::vector<PointLight>& lights);
    void render(const Camera& camera, int width, int height, int samples, int depth,
                float whiteLevel, const std::filesystem::path& output);

private:
    Vec3 trace(const Vec3& origin, const Vec3& direction, int depth);
    Vec3 directLight(const Hit& hit, const Vec3& view, const Vec3& origin) const;
    Vec3 sampleHemisphere(const Vec3& normal);

    const Scene& scene;
    const std::vector<PointLight>& lights;
    std::mt19937 pathRandom{19};
    std::uniform_real_distribution<float> random{0.0f, 1.0f};
};
