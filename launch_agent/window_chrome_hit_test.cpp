#include <algorithm>
#include <launch_agent/window_chrome_hit_test.hpp>

namespace TengdenSimulator::LaunchAgent {

WindowChromeHit hitTestWindowChrome(const WindowChromeHitTestInput& input)
{
    const auto width = input.windowSize.width();
    const auto height = input.windowSize.height();
    const auto x = input.position.x();
    const auto y = input.position.y();
    if (width <= 0 || height <= 0 || x < 0 || y < 0 || x >= width
        || y >= height)
        return WindowChromeHit::Client;

    const auto border = std::max(0, input.resizeBorder);
    if (!input.maximized && border > 0)
    {
        const bool left = x < border;
        const bool right = x >= width - border;
        const bool top = y < border;
        const bool bottom = y >= height - border;
        if (top && left)
            return WindowChromeHit::TopLeft;
        if (top && right)
            return WindowChromeHit::TopRight;
        if (bottom && left)
            return WindowChromeHit::BottomLeft;
        if (bottom && right)
            return WindowChromeHit::BottomRight;
        if (left)
            return WindowChromeHit::Left;
        if (right)
            return WindowChromeHit::Right;
        if (top)
            return WindowChromeHit::Top;
        if (bottom)
            return WindowChromeHit::Bottom;
    }

    const auto titleHeight = std::max(0, input.titleBarHeight);
    const auto buttonWidth = std::max(0, input.captionButtonWidth);
    if (y >= titleHeight)
        return WindowChromeHit::Client;
    if (buttonWidth > 0)
    {
        if (x >= width - buttonWidth)
            return WindowChromeHit::CloseButton;
        if (x >= width - 2 * buttonWidth)
            return WindowChromeHit::MaximizeButton;
        if (x >= width - 3 * buttonWidth)
            return WindowChromeHit::MinimizeButton;
    }
    if (x < titleHeight)
        return WindowChromeHit::SystemMenu;
    return WindowChromeHit::Caption;
}

}  // namespace TengdenSimulator::LaunchAgent
