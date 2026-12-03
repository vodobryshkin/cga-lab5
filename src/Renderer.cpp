#include "Renderer.h"

#include <algorithm>
#include <fstream>
#include <stdexcept>

namespace {
constexpr float PI = 3.14159265358979323846f;

Vec3 reflection(const Material& material, const Vec3& normal,
                const Vec3& view, const Vec3& light) {
    float alignment = std::max(0.0f, view.dot((-light).reflected(normal)));
    float phong = (material.exponent + 2.0f) / (2.0f * PI);
    phong *= std::pow(alignment, material.exponent);
    return material.diffuse * (1.0f / PI) + material.specular * phong;
}

unsigned char toByte(float value, float whiteLevel) {
    float relative = std::clamp(value / whiteLevel, 0.0f, 1.0f);
    return static_cast<unsigned char>(std::lround(255.0f * std::pow(relative, 1.0f / 2.2f)));
}
}

Camera::Camera(const Vec3& position, const Vec3& target, float fieldOfView)
    : position(position), forward((target - position).unit()),
      halfHeight(std::tan(fieldOfView * PI / 360.0f)) {
    if (forward.dot(forward) == 0.0f) {
        throw std::runtime_error("Camera position and target must differ");
    }
    Vec3 worldUp = std::abs(forward.y) > 0.999f ? Vec3{0, 0, 1} : Vec3{0, 1, 0};
    right = forward.cross(worldUp).unit();
    up = right.cross(forward);
}

Vec3 Camera::direction(float x, float y, int width, int height) const {
    float aspect = static_cast<float>(width) / height;
    float screenX = (2.0f * x / width - 1.0f) * halfHeight * aspect;
    float screenY = (1.0f - 2.0f * y / height) * halfHeight;
    return (forward + right * screenX + up * screenY).unit();
}

const Vec3& Camera::getPosition() const {
    return position;
}

Renderer::Renderer(const Scene& scene, const std::vector<PointLight>& lights)
    : scene(scene), lights(lights) {}

Vec3 Renderer::directLight(const Hit& hit, const Vec3& view, const Vec3& origin) const {
    Vec3 result;
    for (const PointLight& light : lights) {
        Vec3 offset = light.position - hit.position;
        float distanceSquared = offset.dot(offset);
        if (distanceSquared <= Scene::EPSILON * Scene::EPSILON) {
            continue;
        }

        Vec3 direction = offset * (1.0f / std::sqrt(distanceSquared));
        float surfaceCosine = hit.normal.dot(direction);
        float lightCosine = light.direction.dot(-direction);
        if (surfaceCosine <= 0.0f || lightCosine <= 0.0f
            || hit.geometricNormal.dot(direction) <= 0.0f
            || scene.occluded(origin, light.position)) {
            continue;
        }

        Vec3 brdf = reflection(*hit.material, hit.normal, view, direction);
        result = result + brdf * light.intensity * (surfaceCosine * lightCosine / distanceSquared);
    }
    return result;
}

Vec3 Renderer::sampleHemisphere(const Vec3& normal) {
    float sample = random(pathRandom);
    float radius = std::sqrt(sample);
    float angle = 2.0f * PI * random(pathRandom);

    Vec3 axis = std::abs(normal.y) > 0.9f ? Vec3{1, 0, 0} : Vec3{0, 1, 0};
    Vec3 tangent = axis.cross(normal).unit();
    Vec3 bitangent = normal.cross(tangent);
    return tangent * (radius * std::cos(angle))
           + bitangent * (radius * std::sin(angle)) + normal * std::sqrt(1.0f - sample);
}

Vec3 Renderer::trace(const Vec3& origin, const Vec3& direction, int depth) {
    Vec3 rayOrigin = origin;
    Vec3 rayDirection = direction;
    Vec3 result;
    Vec3 weight{1, 1, 1};

    for (int bounce = 0; bounce < depth; ++bounce) {
        Hit hit;
        if (!scene.intersect(rayOrigin, rayDirection, hit)) {
            break;
        }

        rayOrigin = hit.position + hit.geometricNormal * Scene::EPSILON;
        Vec3 view = -rayDirection;
        result = result + weight * directLight(hit, view, rayOrigin);
        if (bounce + 1 == depth) {
            break;
        }

        const Material& material = *hit.material;
        float mirrorProbability = material.mirror;
        if (mirrorProbability > 0.0f && random(pathRandom) < mirrorProbability) {
            rayDirection = rayDirection.reflected(hit.normal);
        } else {
            rayDirection = sampleHemisphere(hit.normal);
            Vec3 brdf = reflection(material, hit.normal, view, rayDirection);
            weight = weight * brdf * (PI / (1.0f - mirrorProbability));
        }
        if (hit.geometricNormal.dot(rayDirection) <= 0.0f) {
            break;
        }
    }

    return result;
}

void Renderer::render(const Camera& camera, int width, int height, int samples, int depth,
                      float whiteLevel, const std::filesystem::path& output) {
    std::vector<unsigned char> image(width * height * 3);
    std::mt19937 cameraRandom{7};

    std::size_t offset = 0;
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            Vec3 color;
            for (int sample = 0; sample < samples; ++sample) {
                float sampleX = x + random(cameraRandom);
                float sampleY = y + random(cameraRandom);
                Vec3 direction = camera.direction(sampleX, sampleY, width, height);
                color = color + trace(camera.getPosition(), direction, depth);
            }
            color = color * (1.0f / samples);
            image[offset++] = toByte(color.x, whiteLevel);
            image[offset++] = toByte(color.y, whiteLevel);
            image[offset++] = toByte(color.z, whiteLevel);
        }
    }

    std::ofstream file(output, std::ios::binary);
    file << "P6\n" << width << ' ' << height << "\n255\n";
    file.write(reinterpret_cast<const char*>(image.data()), image.size());
    if (!file) {
        throw std::runtime_error("Cannot write image: " + output.string());
    }
}
