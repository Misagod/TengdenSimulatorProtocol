#pragma once

#include <QPoint>
#include <QSize>

namespace TengdenSimulator::LaunchAgent {

enum class WindowChromeHit
{
    Client,
    Caption,
    SystemMenu,
    Left,
    Right,
    Top,
    Bottom,
    TopLeft,
    TopRight,
    BottomLeft,
    BottomRight,
    MinimizeButton,
    MaximizeButton,
    CloseButton
};

struct WindowChromeHitTestInput
{
    QSize windowSize;
    QPoint position;
    int resizeBorder = 0;
    int titleBarHeight = 0;
    int captionButtonWidth = 0;
    bool maximized = false;
};

WindowChromeHit hitTestWindowChrome(const WindowChromeHitTestInput& input);

}  // namespace TengdenSimulator::LaunchAgent
