#pragma once

#include <cstdint>
#include <vector>

using StageTime = uint64_t;
struct Stage {
  Stage *prev;
  std::vector<Stage *> next;
  StageTime time;
};

class CV32E40X_Vicuna2 {};
class CV32A60X_Vicuna2 {};