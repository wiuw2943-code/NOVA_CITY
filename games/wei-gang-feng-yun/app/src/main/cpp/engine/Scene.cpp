#include "Scene.h"

namespace nova {
void Scene::addEntity(const Entity& entity) {
    entities_.push_back(entity);
}
const std::vector<Entity>& Scene::entities() const {
    return entities_;
}
}
