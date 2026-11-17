#pragma once

#include <array>
namespace TengdenSimulator {
namespace Ctk0 {

struct FlowControl
{
    std::array<char, 11> magicWord
        = {'F', 'l', 'o', 'w', 'C', 'o', 'n', 't', 'r', 'o', 'l'};
};

}  // namespace Ctk0
}  // namespace TengdenSimulator