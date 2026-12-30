// Off Windows there are no labels yet (ADR 0016 rule 2).
#include "label_drawer.h"

namespace spyglass::xplane {

struct LabelDrawer::Impl {};

LabelDrawer::LabelDrawer(std::function<void(const std::string&)>) {}
LabelDrawer::~LabelDrawer() = default;
bool LabelDrawer::start() { return false; }
void LabelDrawer::draw(const std::vector<label::Shown>&, Scale) {}
void LabelDrawer::stop() {}

}  // namespace spyglass::xplane
