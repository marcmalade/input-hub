#pragma once
#include "inputhub/interaction/interaction.hpp"
#include "inputhub/routing/routing.hpp"
#include "inputhub/outputs/osc.hpp"
#ifdef _WIN32
#include "inputhub/outputs/midi.hpp"
#endif

namespace inputhub {
// Load session configuration only; persistence/project management is separate.
bool load_routing_config(const QString& path,interaction::Engine& interaction,
    routing::Engine& routes,
    std::vector<std::shared_ptr<outputs::OscDestination>>& osc_outputs,
#ifdef _WIN32
    std::vector<std::shared_ptr<outputs::MidiDestination>>& midi_outputs,
#endif
    QString& error);
}
