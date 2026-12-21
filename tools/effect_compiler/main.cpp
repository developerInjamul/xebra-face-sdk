#include "core/effects/effect_package.h"

#include <cstdio>
#include <string>
#include <unordered_set>

int main(int argc, char** argv) {
  if (argc < 2) {
    std::fprintf(stderr, "Usage: %s <effect1.far> [effect2.far ...]\n", argv[0]);
    return 1;
  }

  int failures = 0;
  for (int i = 1; i < argc; ++i) {
    const std::string path = argv[i];
    auto res = far::effects::EffectPackage::LoadFromFile(path);
    if (!res.ok()) {
      std::fprintf(stderr, "[FAIL] %s: %s\n", path.c_str(), res.status().message().c_str());
      ++failures;
      continue;
    }

    const auto& pkg = res.value();
    std::unordered_set<std::string> node_ids;
    for (const auto& n : pkg.nodes) {
      node_ids.insert(n.id);
    }

    bool link_ok = true;
    for (const auto& t : pkg.triggers) {
      if (!t.target_node_id.empty() && node_ids.find(t.target_node_id) == node_ids.end()) {
        std::fprintf(stderr, "[FAIL] %s: trigger '%s' targets unknown node '%s'\n",
                     path.c_str(), t.id.c_str(), t.target_node_id.c_str());
        link_ok = false;
        ++failures;
      }
    }

    if (link_ok) {
      std::printf("[OK] %s (name='%s', v%u, nodes=%zu, triggers=%zu)\n",
                  path.c_str(), pkg.name.c_str(), pkg.version,
                  pkg.nodes.size(), pkg.triggers.size());
    }
  }

  return (failures == 0) ? 0 : 1;
}
