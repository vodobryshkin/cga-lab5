#pragma once

#include "Vec3.h"

#include <embree4/rtcore.h>

#include <array>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

struct Material {
    Vec3 diffuse;
    Vec3 specular;
    float exponent;
    float mirror;
};

struct PointLight {
    Vec3 position;
    Vec3 direction;
    Vec3 intensity;
};

struct Hit {
    Vec3 position;
    Vec3 normal;
    Vec3 geometricNormal;
    const Material* material;
};

class Scene {
public:
    Scene();
    ~Scene();
    Scene(const Scene&) = delete;
    Scene& operator=(const Scene&) = delete;

    void addObj(const std::filesystem::path& path,
                const std::map<std::string, Material>& materials);
    void addFloor(const Material& material);
    void commit();
    bool intersect(const Vec3& origin, const Vec3& direction, Hit& hit) const;
    bool occluded(const Vec3& origin, const Vec3& lightPosition) const;

    static constexpr float EPSILON = 0.0001f;

private:
    struct Face {
        std::array<unsigned, 3> vertices;
        std::array<int, 3> normals;
        const Material* material;
    };

    struct Mesh {
        std::vector<Vec3> normals;
        std::vector<Face> faces;
    };

    unsigned attach(const std::vector<Vec3>& vertices, const Mesh& mesh);

    RTCDevice device;
    RTCScene scene;
    std::map<unsigned, Mesh> meshes;
};
