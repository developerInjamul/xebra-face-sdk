#include "core/effects/effect_package.h"
#include "core/effects/effect_crypto.h"

#include <cctype>
#include <cstdlib>
#include <fstream>
#include <sstream>

namespace far {
namespace effects {

namespace {

// Minimal, zero-dependency, fuzz-safe recursive-descent JSON parser for .far v1 manifests.
class JsonParser {
 public:
  explicit JsonParser(const std::string& src) : src_(src) {}

  bool SkipWs() {
    while (pos_ < src_.size() &&
           (src_[pos_] == ' ' || src_[pos_] == '\t' || src_[pos_] == '\n' || src_[pos_] == '\r')) {
      ++pos_;
    }
    return pos_ < src_.size();
  }

  bool Expect(char ch) {
    if (!SkipWs() || src_[pos_] != ch) {
      return false;
    }
    ++pos_;
    return true;
  }

  bool ParseString(std::string& out) {
    if (!Expect('"')) {
      return false;
    }
    out.clear();
    while (pos_ < src_.size()) {
      const char c = src_[pos_++];
      if (c == '"') {
        return true;
      }
      if (c == '\\') {
        if (pos_ >= src_.size()) return false;
        const char esc = src_[pos_++];
        switch (esc) {
          case '"': out.push_back('"'); break;
          case '\\': out.push_back('\\'); break;
          case '/': out.push_back('/'); break;
          case 'n': out.push_back('\n'); break;
          case 't': out.push_back('\t'); break;
          default: out.push_back(esc); break;
        }
      } else {
        out.push_back(c);
      }
      if (out.size() > 4096u) {
        return false;  // Bounded string length
      }
    }
    return false;
  }

  bool ParseNumber(double& out) {
    if (!SkipWs()) return false;
    const size_t start = pos_;
    if (src_[pos_] == '-') ++pos_;
    bool has_digit = false;
    while (pos_ < src_.size() && std::isdigit(static_cast<unsigned char>(src_[pos_]))) {
      has_digit = true;
      ++pos_;
    }
    if (pos_ < src_.size() && src_[pos_] == '.') {
      ++pos_;
      while (pos_ < src_.size() && std::isdigit(static_cast<unsigned char>(src_[pos_]))) {
        has_digit = true;
        ++pos_;
      }
    }
    if (!has_digit) return false;
    out = std::strtod(src_.substr(start, pos_ - start).c_str(), nullptr);
    return true;
  }

  bool ParseBool(bool& out) {
    if (!SkipWs()) return false;
    if (src_.compare(pos_, 4, "true") == 0) {
      pos_ += 4;
      out = true;
      return true;
    }
    if (src_.compare(pos_, 5, "false") == 0) {
      pos_ += 5;
      out = false;
      return true;
    }
    return false;
  }

  bool SkipValue(int depth = 0) {
    if (depth > 16 || !SkipWs()) return false;
    const char c = src_[pos_];
    if (c == '"') {
      std::string dummy;
      return ParseString(dummy);
    }
    if (c == '{') {
      ++pos_;
      if (SkipWs() && src_[pos_] == '}') { ++pos_; return true; }
      while (true) {
        std::string key;
        if (!ParseString(key) || !Expect(':') || !SkipValue(depth + 1)) return false;
        if (SkipWs() && src_[pos_] == ',') { ++pos_; continue; }
        return Expect('}');
      }
    }
    if (c == '[') {
      ++pos_;
      if (SkipWs() && src_[pos_] == ']') { ++pos_; return true; }
      while (true) {
        if (!SkipValue(depth + 1)) return false;
        if (SkipWs() && src_[pos_] == ',') { ++pos_; continue; }
        return Expect(']');
      }
    }
    if (c == 't' || c == 'f') {
      bool b = false;
      return ParseBool(b);
    }
    if (src_.compare(pos_, 4, "null") == 0) {
      pos_ += 4;
      return true;
    }
    double d = 0.0;
    return ParseNumber(d);
  }

  char Peek() {
    SkipWs();
    return (pos_ < src_.size()) ? src_[pos_] : '\0';
  }

  bool HasTrailingGarbage() {
    return SkipWs();
  }

 private:
  const std::string& src_;
  size_t pos_ = 0u;
};

bool ParseNodeType(const std::string& s, EffectNodeType& out) {
  if (s == "sprite_2d") { out = EffectNodeType::Sprite2D; return true; }
  if (s == "accessory_3d") { out = EffectNodeType::Accessory3D; return true; }
  if (s == "makeup") { out = EffectNodeType::Makeup; return true; }
  if (s == "beauty") { out = EffectNodeType::Beauty; return true; }
  return false;
}

bool ParseTriggerCond(const std::string& s, TriggerCondition& out) {
  if (s == "always") { out = TriggerCondition::Always; return true; }
  if (s == "mouth_open") { out = TriggerCondition::MouthOpen; return true; }
  if (s == "blink") { out = TriggerCondition::Blink; return true; }
  if (s == "head_turn_left") { out = TriggerCondition::HeadTurnLeft; return true; }
  if (s == "head_turn_right") { out = TriggerCondition::HeadTurnRight; return true; }
  if (s == "tap") { out = TriggerCondition::Tap; return true; }
  if (s == "timer") { out = TriggerCondition::Timer; return true; }
  return false;
}

}  // namespace

Result<EffectPackage> EffectPackage::ParseFromString(const std::string& json_text) {
  if (json_text.empty() || json_text.size() > kMaxEffectFileBytes) {
    return Status::EffectError("Effect manifest empty or exceeds size limit");
  }

  std::string decoded;
  const std::string* active_json = &json_text;
  if (EffectCrypto::IsEncryptedEnvelope(json_text)) {
    Result<std::string> dec_res = EffectCrypto::Decrypt(json_text, "");
    if (!dec_res.ok()) {
      return dec_res.status();
    }
    decoded = std::move(dec_res.value());
    active_json = &decoded;
  }

  JsonParser p(*active_json);
  if (!p.Expect('{')) {
    return Status::EffectError("Effect manifest must be a JSON object");
  }

  EffectPackage pkg;
  bool has_version = false;
  bool has_name = false;

  if (p.Peek() != '}') {
    while (true) {
      std::string key;
      if (!p.ParseString(key) || !p.Expect(':')) {
        return Status::EffectError("Malformed key in effect manifest");
      }

      if (key == "version") {
        double v = 0.0;
        if (!p.ParseNumber(v) || static_cast<uint32_t>(v) != kFarEffectFormatVersion) {
          return Status::EffectError("Unsupported .far manifest version");
        }
        pkg.version = static_cast<uint32_t>(v);
        has_version = true;
      } else if (key == "name") {
        if (!p.ParseString(pkg.name) || pkg.name.empty()) {
          return Status::EffectError("Effect name must be a non-empty string");
        }
        has_name = true;
      } else if (key == "signature") {
        if (!p.ParseString(pkg.signature)) {
          return Status::EffectError("Invalid signature string");
        }
      } else if (key == "nodes") {
        if (!p.Expect('[')) return Status::EffectError("nodes must be an array");
        if (p.Peek() != ']') {
          while (true) {
            if (pkg.nodes.size() >= kMaxEffectNodes) {
              return Status::EffectError("Too many effect nodes");
            }
            if (!p.Expect('{')) return Status::EffectError("node must be an object");
            EffectNode node;
            bool has_id = false;
            bool has_type = false;
            if (p.Peek() != '}') {
              while (true) {
                std::string nk;
                if (!p.ParseString(nk) || !p.Expect(':')) return Status::EffectError("Malformed node key");
                if (nk == "id") {
                  if (!p.ParseString(node.id) || node.id.empty()) return Status::EffectError("Invalid node id");
                  has_id = true;
                } else if (nk == "type") {
                  std::string ts;
                  if (!p.ParseString(ts) || !ParseNodeType(ts, node.type)) return Status::EffectError("Invalid node type");
                  has_type = true;
                } else if (nk == "asset") {
                  if (!p.ParseString(node.asset_path)) return Status::EffectError("Invalid asset path");
                } else if (nk == "anchor") {
                  if (!p.ParseString(node.anchor)) return Status::EffectError("Invalid anchor");
                } else if (nk == "opacity") {
                  double op = 1.0;
                  if (!p.ParseNumber(op)) return Status::EffectError("Invalid opacity");
                  node.opacity = static_cast<float>(op);
                } else if (nk == "scale") {
                  double sc = 1.0;
                  if (!p.ParseNumber(sc)) return Status::EffectError("Invalid scale");
                  node.scale = static_cast<float>(sc);
                } else if (nk == "depth_occlusion") {
                  if (!p.ParseBool(node.depth_occlusion)) return Status::EffectError("Invalid depth_occlusion");
                } else if (nk == "color") {
                  std::string hex;
                  if (!p.ParseString(hex)) return Status::EffectError("Invalid color");
                  if (hex.size() == 7u && hex[0] == '#') {
                    auto hex_byte = [&](size_t off) -> float {
                      unsigned int v = 0;
                      for (size_t i = 0; i < 2; ++i) {
                        char c = hex[off + i];
                        v <<= 4;
                        if (c >= '0' && c <= '9') v |= static_cast<unsigned int>(c - '0');
                        else if (c >= 'a' && c <= 'f') v |= static_cast<unsigned int>(10 + c - 'a');
                        else if (c >= 'A' && c <= 'F') v |= static_cast<unsigned int>(10 + c - 'A');
                      }
                      return static_cast<float>(v) / 255.0f;
                    };
                    node.color_rgba[0] = hex_byte(1);
                    node.color_rgba[1] = hex_byte(3);
                    node.color_rgba[2] = hex_byte(5);
                    node.color_rgba[3] = 1.0f;
                  }
                } else if (nk == "enabled") {
                  if (!p.ParseBool(node.initially_enabled)) return Status::EffectError("Invalid enabled flag");
                } else {
                  if (!p.SkipValue()) return Status::EffectError("Invalid node field");
                }
                if (p.Peek() == ',') { p.Expect(','); continue; }
                break;
              }
            }
            if (!p.Expect('}') || !has_id || !has_type) {
              return Status::EffectError("Node missing required id or type");
            }
            pkg.nodes.push_back(std::move(node));
            if (p.Peek() == ',') { p.Expect(','); continue; }
            break;
          }
        }
        if (!p.Expect(']')) return Status::EffectError("Unterminated nodes array");
      } else if (key == "triggers") {
        if (!p.Expect('[')) return Status::EffectError("triggers must be an array");
        if (p.Peek() != ']') {
          while (true) {
            if (pkg.triggers.size() >= kMaxEffectTriggers) {
              return Status::EffectError("Too many triggers");
            }
            if (!p.Expect('{')) return Status::EffectError("trigger must be an object");
            EffectTrigger trig;
            if (p.Peek() != '}') {
              while (true) {
                std::string tk;
                if (!p.ParseString(tk) || !p.Expect(':')) return Status::EffectError("Malformed trigger key");
                if (tk == "id") {
                  if (!p.ParseString(trig.id)) return Status::EffectError("Invalid trigger id");
                } else if (tk == "condition") {
                  std::string cs;
                  if (!p.ParseString(cs) || !ParseTriggerCond(cs, trig.condition)) {
                    return Status::EffectError("Invalid trigger condition");
                  }
                } else if (tk == "threshold") {
                  double th = 0.5;
                  if (!p.ParseNumber(th)) return Status::EffectError("Invalid threshold");
                  trig.threshold = static_cast<float>(th);
                } else if (tk == "target_node") {
                  if (!p.ParseString(trig.target_node_id)) return Status::EffectError("Invalid target_node");
                } else if (tk == "enable") {
                  if (!p.ParseBool(trig.enable_on_trigger)) return Status::EffectError("Invalid enable flag");
                } else {
                  if (!p.SkipValue()) return Status::EffectError("Invalid trigger field");
                }
                if (p.Peek() == ',') { p.Expect(','); continue; }
                break;
              }
            }
            if (!p.Expect('}')) return Status::EffectError("Unterminated trigger object");
            pkg.triggers.push_back(std::move(trig));
            if (p.Peek() == ',') { p.Expect(','); continue; }
            break;
          }
        }
        if (!p.Expect(']')) return Status::EffectError("Unterminated triggers array");
      } else if (key == "params") {
        if (!p.Expect('{')) return Status::EffectError("params must be an object");
        if (p.Peek() != '}') {
          while (true) {
            std::string pk;
            double pv = 0.0;
            if (!p.ParseString(pk) || !p.Expect(':') || !p.ParseNumber(pv)) {
              return Status::EffectError("Invalid param entry");
            }
            pkg.default_params[pk] = static_cast<float>(pv);
            if (p.Peek() == ',') { p.Expect(','); continue; }
            break;
          }
        }
        if (!p.Expect('}')) return Status::EffectError("Unterminated params object");
      } else {
        if (!p.SkipValue()) return Status::EffectError("Invalid field value");
      }

      if (p.Peek() == ',') {
        p.Expect(',');
        continue;
      }
      break;
    }
  }

  if (!p.Expect('}') || p.HasTrailingGarbage()) {
    return Status::EffectError("Malformed JSON object in effect manifest");
  }
  if (!has_version || !has_name) {
    return Status::EffectError("Effect manifest missing required version or name");
  }
  return pkg;
}

Result<EffectPackage> EffectPackage::LoadFromFile(const std::string& path) {
  if (path.empty()) {
    return Status::InvalidArgument("Effect path must not be empty");
  }
  std::ifstream ifs(path, std::ios::binary | std::ios::ate);
  if (!ifs.is_open()) {
    return Status::EffectError("Failed to open effect file: " + path);
  }
  const std::streamsize sz = ifs.tellg();
  if (sz <= 0 || static_cast<size_t>(sz) > kMaxEffectFileBytes) {
    return Status::EffectError("Effect file empty or exceeds size limit");
  }
  ifs.seekg(0, std::ios::beg);
  std::ostringstream ss;
  ss << ifs.rdbuf();
  return ParseFromString(ss.str());
}

}  // namespace effects
}  // namespace far
