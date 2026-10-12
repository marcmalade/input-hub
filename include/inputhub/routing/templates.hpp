#pragma once
#include "inputhub/routing/routing.hpp"

namespace inputhub::routing {
struct DestinationTemplate { std::string name,description;
    std::vector<RouteConfig> routes; };
std::vector<std::string> template_names();
// Templates only produce editable route configurations; runtime behavior stays
// in the shared routing engine. OSC path/port are user configurable.
DestinationTemplate make_template(const std::string& name,
    const std::shared_ptr<Destination>& destination);
}
