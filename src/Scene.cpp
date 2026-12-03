#include "Scene.h"

#include <fstream>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <utility>

namespace {
int readIndex(const std::string& value, int size) {
    std::size_t end = 0;
    int index = std::stoi(value, &end);
    if (end != value.size() || index == 0) {
        throw std::runtime_error("Invalid OBJ index");
    }

    index = index > 0 ? index - 1 : size + index;
    if (index < 0 || index >= size) {
        throw std::runtime_error("OBJ index is out of range");
    }
    return index;
}

RTCRay makeRay(const Vec3& origin, const Vec3& direction, float farDistance) {
    RTCRay ray{};
    ray.org_x = origin.x;
    ray.org_y = origin.y;
    ray.org_z = origin.z;
    ray.dir_x = direction.x;
    ray.dir_y = direction.y;
    ray.dir_z = direction.z;
    ray.tnear = Scene::EPSILON;
    ray.tfar = farDistance;
    ray.mask = 0xFFFFFFFFu;
    return ray;
}
}

Scene::Scene() {
    device = rtcNewDevice(nullptr);
    if (!device) {
        throw std::runtime_error("Could not start Embree");
    }
    scene = rtcNewScene(device);
    if (!scene) {
        rtcReleaseDevice(device);
        throw std::runtime_error("Could not create an Embree scene");
    }
}

Scene::~Scene() {
    rtcReleaseScene(scene);
    rtcReleaseDevice(device);
}

void Scene::addObj(const std::filesystem::path& path,
                   const std::map<std::string, Material>& materials) {
    std::ifstream input(path);
    if (!input) {
        throw std::runtime_error("Cannot open OBJ: " + path.string());
    }

    const Material* material = &materials.at("model");
    std::vector<Vec3> vertices;
    Mesh mesh;
    std::string line;
    while (std::getline(input, line)) {
        std::istringstream row(line);
        std::string type;
        row >> type;

        if (type == "v" || type == "vn") {
            Vec3 value;
            if (!(row >> value)) {
                throw std::runtime_error("Invalid OBJ vertex or normal");
            }
            (type == "v" ? vertices : mesh.normals).push_back(value);
        } else if (type == "usemtl") {
            std::string name;
            row >> name;
            auto found = materials.find(name);
            material = found == materials.end() ? &materials.at("model") : &found->second;
        } else if (type == "f") {
            std::vector<unsigned> faceVertices;
            std::vector<int> faceNormals;
            std::string corner;
            while (row >> corner && corner.front() != '#') {
                std::size_t first = corner.find('/');
                std::size_t last = corner.rfind('/');
                faceVertices.push_back(readIndex(corner.substr(0, first), vertices.size()));

                int normal = -1;
                if (first != last && last + 1 < corner.size()) {
                    normal = readIndex(corner.substr(last + 1), mesh.normals.size());
                }
                faceNormals.push_back(normal);
            }
            if (faceVertices.size() < 3) {
                throw std::runtime_error("OBJ face has fewer than three vertices");
            }
            for (std::size_t i = 1; i + 1 < faceVertices.size(); ++i) {
                mesh.faces.push_back({
                    {faceVertices[0], faceVertices[i], faceVertices[i + 1]},
                    {faceNormals[0], faceNormals[i], faceNormals[i + 1]},
                    material
                });
            }
        }
    }

    if (mesh.faces.empty()) {
        throw std::runtime_error("No faces in OBJ: " + path.string());
    }
    unsigned id = attach(vertices, mesh);
    meshes.emplace(id, std::move(mesh));
}

void Scene::addFloor(const Material& material) {
    std::vector<Vec3> vertices = {
        {-25, 0, -25}, {-25, 0, 25}, {25, 0, 25}, {25, 0, -25}
    };
    Mesh mesh;
    mesh.faces = {{{0, 1, 2}, {-1, -1, -1}, &material},
                  {{0, 2, 3}, {-1, -1, -1}, &material}};
    unsigned id = attach(vertices, mesh);
    meshes.emplace(id, std::move(mesh));
}

unsigned Scene::attach(const std::vector<Vec3>& vertices, const Mesh& mesh) {
    RTCGeometry geometry = rtcNewGeometry(device, RTC_GEOMETRY_TYPE_TRIANGLE);
    if (!geometry) {
        throw std::runtime_error("Could not create Embree geometry");
    }

    auto* vertexBuffer = static_cast<float*>(rtcSetNewGeometryBuffer(
        geometry, RTC_BUFFER_TYPE_VERTEX, 0, RTC_FORMAT_FLOAT3,
        3 * sizeof(float), vertices.size()));
    auto* indexBuffer = static_cast<unsigned*>(rtcSetNewGeometryBuffer(
        geometry, RTC_BUFFER_TYPE_INDEX, 0, RTC_FORMAT_UINT3,
        3 * sizeof(unsigned), mesh.faces.size()));
    if (!vertexBuffer || !indexBuffer) {
        rtcReleaseGeometry(geometry);
        throw std::runtime_error("Could not allocate Embree geometry buffers");
    }

    for (std::size_t i = 0; i < vertices.size(); ++i) {
        vertexBuffer[3 * i] = vertices[i].x;
        vertexBuffer[3 * i + 1] = vertices[i].y;
        vertexBuffer[3 * i + 2] = vertices[i].z;
    }
    for (std::size_t i = 0; i < mesh.faces.size(); ++i) {
        for (std::size_t corner = 0; corner < 3; ++corner) {
            indexBuffer[3 * i + corner] = mesh.faces[i].vertices[corner];
        }
    }

    rtcCommitGeometry(geometry);
    unsigned id = rtcAttachGeometry(scene, geometry);
    rtcReleaseGeometry(geometry);
    if (id == RTC_INVALID_GEOMETRY_ID || rtcGetDeviceError(device) != RTC_ERROR_NONE) {
        throw std::runtime_error("Could not attach Embree geometry");
    }
    return id;
}

void Scene::commit() {
    rtcCommitScene(scene);
    if (rtcGetDeviceError(device) != RTC_ERROR_NONE) {
        throw std::runtime_error("Could not commit the Embree scene");
    }
}

bool Scene::intersect(const Vec3& origin, const Vec3& direction, Hit& hit) const {
    RTCRayHit query{};
    query.ray = makeRay(origin, direction, std::numeric_limits<float>::infinity());
    query.hit.geomID = RTC_INVALID_GEOMETRY_ID;

    rtcIntersect1(scene, &query);
    if (query.hit.geomID == RTC_INVALID_GEOMETRY_ID) {
        return false;
    }

    const Mesh& mesh = meshes.at(query.hit.geomID);
    const Face& face = mesh.faces[query.hit.primID];
    Vec3 geometry = Vec3{query.hit.Ng_x, query.hit.Ng_y, query.hit.Ng_z}.unit();
    if (geometry.dot(direction) > 0.0f) {
        geometry = -geometry;
    }

    Vec3 normal = geometry;
    const auto& indices = face.normals;
    if (indices[0] >= 0 && indices[1] >= 0 && indices[2] >= 0) {
        float u = query.hit.u;
        float v = query.hit.v;
        normal = (mesh.normals[indices[0]] * (1.0f - u - v)
                  + mesh.normals[indices[1]] * u + mesh.normals[indices[2]] * v).unit();
        if (normal.dot(geometry) < 0.0f) {
            normal = -normal;
        }
        if (normal.dot(direction) >= 0.0f) {
            normal = geometry;
        }
    }

    hit = {origin + direction * query.ray.tfar, normal, geometry, face.material};
    return true;
}

bool Scene::occluded(const Vec3& origin, const Vec3& lightPosition) const {
    Vec3 offset = lightPosition - origin;
    float distance = std::sqrt(offset.dot(offset));
    if (distance <= 2.0f * EPSILON) {
        return false;
    }

    RTCRay ray = makeRay(origin, offset * (1.0f / distance), distance - EPSILON);
    rtcOccluded1(scene, &ray);
    return ray.tfar < 0.0f;
}
