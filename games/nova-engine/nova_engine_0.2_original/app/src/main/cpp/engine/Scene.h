#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include "Math.h"

namespace nova {
struct Entity {
    std::uint32_t id{0};
    std::string name;
    Vec3 position;
    Vec3 rotation;
    Vec3 scale{1.0f, 1.0f, 1.0f};
};

class Scene {
public:
    void addEntity(const Entity& entity);
    const std::vector<Entity>& entities() const;
private:
    std::vector<Entity> entities_;
};
}
