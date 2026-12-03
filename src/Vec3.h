#pragma once

#include <cmath>
#include <istream>

struct Vec3 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;

    Vec3 operator+(const Vec3& other) const {
        return {x + other.x, y + other.y, z + other.z};
    }

    Vec3 operator-(const Vec3& other) const {
        return {x - other.x, y - other.y, z - other.z};
    }

    Vec3 operator-() const {
        return {-x, -y, -z};
    }

    Vec3 operator*(float factor) const {
        return {x * factor, y * factor, z * factor};
    }

    Vec3 operator*(const Vec3& other) const {
        return {x * other.x, y * other.y, z * other.z};
    }

    float dot(const Vec3& other) const {
        return x * other.x + y * other.y + z * other.z;
    }

    Vec3 cross(const Vec3& other) const {
        return {y * other.z - z * other.y,
                z * other.x - x * other.z,
                x * other.y - y * other.x};
    }

    Vec3 unit() const {
        float length = std::sqrt(dot(*this));
        return length > 0.0f ? *this * (1.0f / length) : Vec3{};
    }

    Vec3 reflected(const Vec3& normal) const {
        return *this - normal * (2.0f * dot(normal));
    }
};

inline std::istream& operator>>(std::istream& input, Vec3& value) {
    return input >> value.x >> value.y >> value.z;
}
