#include "Renderer.h"

#include <fstream>
#include <iostream>
#include <stdexcept>

namespace {
void requireLabel(std::istream& input, const std::string& expected) {
    std::string label;
    if (!(input >> label) || label != expected) {
        throw std::runtime_error("Expected '" + expected + "' in the scene file");
    }
}

bool nonNegative(const Vec3& value) {
    return value.x >= 0.0f && value.y >= 0.0f && value.z >= 0.0f;
}

struct Settings {
    int width;
    int height;
    int samples;
    int depth;
    float whiteLevel;
    Vec3 cameraPosition;
    Vec3 cameraTarget;
    float fieldOfView;
    std::filesystem::path model;
    std::map<std::string, Material> materials;
    std::vector<PointLight> lights;

    static Settings load(const std::filesystem::path& path) {
        std::ifstream input(path);
        if (!input) {
            throw std::runtime_error("Cannot open scene file: " + path.string());
        }

        Settings settings{};
        requireLabel(input, "image");
        if (!(input >> settings.width >> settings.height >> settings.samples
                    >> settings.depth >> settings.whiteLevel)
            || settings.width < 500 || settings.width > 1000
            || settings.height < 500 || settings.height > 1000
            || settings.samples < 1 || settings.depth < 1 || settings.whiteLevel <= 0.0f) {
            throw std::runtime_error("Invalid image parameters");
        }

        requireLabel(input, "camera");
        if (!(input >> settings.cameraPosition >> settings.cameraTarget >> settings.fieldOfView)
            || settings.fieldOfView <= 0.0f || settings.fieldOfView >= 180.0f) {
            throw std::runtime_error("Invalid camera parameters");
        }

        requireLabel(input, "obj");
        std::string modelName;
        if (!(input >> modelName)) {
            throw std::runtime_error("Missing OBJ path");
        }
        settings.model = path.parent_path() / modelName;

        std::string type;
        while (input >> type) {
            if (type == "material") {
                std::string name;
                Material material{};
                if (!(input >> name >> material.diffuse >> material.specular
                            >> material.exponent >> material.mirror)) {
                    throw std::runtime_error("Invalid material row");
                }
                Vec3 sum = material.diffuse + material.specular
                           + Vec3{material.mirror, material.mirror, material.mirror};
                if (!nonNegative(material.diffuse) || !nonNegative(material.specular)
                    || material.exponent < 1.0f || material.mirror < 0.0f
                    || sum.x > 1.0f || sum.y > 1.0f || sum.z > 1.0f) {
                    throw std::runtime_error("Invalid coefficients for material: " + name);
                }
                settings.materials[name] = material;
            } else if (type == "light") {
                PointLight light{};
                Vec3 target;
                if (!(input >> light.position >> target >> light.intensity)
                    || !nonNegative(light.intensity)) {
                    throw std::runtime_error("Invalid light row");
                }
                light.direction = (target - light.position).unit();
                if (light.direction.dot(light.direction) == 0.0f) {
                    throw std::runtime_error("Light position and target must differ");
                }
                settings.lights.push_back(light);
            } else {
                throw std::runtime_error("Unknown scene parameter: " + type);
            }
        }

        if (!settings.materials.count("model") || !settings.materials.count("floor")) {
            throw std::runtime_error("The scene needs 'model' and 'floor' materials");
        }
        return settings;
    }
};
}

int main(int argc, char* argv[]) {
    if (argc > 3) {
        std::cerr << "Usage: cga_lab5 [scene.txt] [result.ppm]\n";
        return 1;
    }

    try {
        std::filesystem::path scenePath = argc > 1 ? argv[1] : "scene.txt";
        std::filesystem::path output = argc > 2 ? argv[2] : "result.ppm";
        Settings settings = Settings::load(scenePath);
        Camera camera(settings.cameraPosition, settings.cameraTarget, settings.fieldOfView);

        Scene scene;
        scene.addObj(settings.model, settings.materials);
        scene.addFloor(settings.materials.at("floor"));
        scene.commit();

        Renderer renderer(scene, settings.lights);
        renderer.render(camera, settings.width, settings.height, settings.samples,
                        settings.depth, settings.whiteLevel, output);
        std::cout << "Saved " << output.string() << '\n';
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
