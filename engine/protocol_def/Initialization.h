#pragma once

#include <array>

namespace TengdenSimulator::SimulationEngine {

struct Initialization
{
    std::array<char, 14> magicWord = {'I',
                                      'n',
                                      'i',
                                      't',
                                      'i',
                                      'a',
                                      'l',
                                      'i',
                                      'z',
                                      'a',
                                      't',
                                      'i',
                                      'o',
                                      'n'};
};

static_assert(Initialization{}.magicWord.size() == 14);

}  // namespace TengdenSimulator::SimulationEngine
