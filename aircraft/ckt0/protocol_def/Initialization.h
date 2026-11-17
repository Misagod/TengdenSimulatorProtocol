#pragma once

#include <qnamespace.h>

#include <array>
namespace TengdenSimulator {
namespace Ctk0 {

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

}  // namespace Ctk0
}  // namespace TengdenSimulator