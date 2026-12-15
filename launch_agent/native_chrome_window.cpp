#include <dwmapi.h>
#include <windows.h>
#include <windowsx.h>

#include <QEvent>
#include <QFontDatabase>
#include <QTimer>
#include <cmath>
#include <launch_agent/native_chrome_window.hpp>
#include <launch_agent/window_chrome_hit_test.hpp>

namespace TengdenSimulator::LaunchAgent {
namespace {
HWND nativeHandle(const QWindow* window)
{
    return reinterpret_cast<HWND>(window->winId());
}

UINT windowDpi(HWND handle)
{
    using GetDpiForWindowFunction = UINT(WINAPI*)(HWND);
    const auto user32 = GetModuleHandleW(L"user32.dll");
    const auto getDpiForWindow = reinterpret_cast<GetDpiForWindowFunction>(
        GetProcAddress(user32, "GetDpiForWindow"));
    return getDpiForWindow ? getDpiForWindow(handle) : USER_DEFAULT_SCREEN_DPI;
}

int systemMetricForDpi(int metric, UINT dpi)
{
    using GetSystemMetricsForDpiFunction = int(WINAPI*)(int, UINT);
    const auto user32 = GetModuleHandleW(L"user32.dll");
    const auto getSystemMetricsForDpi
        = reinterpret_cast<GetSystemMetricsForDpiFunction>(
            GetProcAddress(user32, "GetSystemMetricsForDpi"));
    return getSystemMetricsForDpi ? getSystemMetricsForDpi(metric, dpi)
                                  : GetSystemMetrics(metric);
}

qreal nativeToLogical(int value, UINT dpi)
{
    return qreal(value) * USER_DEFAULT_SCREEN_DPI / dpi;
}

int logicalToNative(qreal value, UINT dpi)
{
    return qRound(value * qreal(dpi) / USER_DEFAULT_SCREEN_DPI);
}

int resizeBorderWidth(UINT dpi)
{
    return systemMetricForDpi(SM_CXSIZEFRAME, dpi)
           + systemMetricForDpi(SM_CXPADDEDBORDER, dpi);
}

LRESULT nativeHit(WindowChromeHit hit)
{
    switch (hit)
    {
        case WindowChromeHit::Caption:
            return HTCAPTION;
        case WindowChromeHit::SystemMenu:
            return HTSYSMENU;
        case WindowChromeHit::Left:
            return HTLEFT;
        case WindowChromeHit::Right:
            return HTRIGHT;
        case WindowChromeHit::Top:
            return HTTOP;
        case WindowChromeHit::Bottom:
            return HTBOTTOM;
        case WindowChromeHit::TopLeft:
            return HTTOPLEFT;
        case WindowChromeHit::TopRight:
            return HTTOPRIGHT;
        case WindowChromeHit::BottomLeft:
            return HTBOTTOMLEFT;
        case WindowChromeHit::BottomRight:
            return HTBOTTOMRIGHT;
        case WindowChromeHit::MinimizeButton:
            return HTMINBUTTON;
        case WindowChromeHit::MaximizeButton:
            return HTMAXBUTTON;
        case WindowChromeHit::CloseButton:
            return HTCLOSE;
        case WindowChromeHit::Client:
            return HTCLIENT;
    }
    return HTCLIENT;
}

NativeChromeWindow::CaptionButton captionButtonForNativeHit(WPARAM hit)
{
    if (hit == HTMINBUTTON)
        return NativeChromeWindow::MinimizeButton;
    if (hit == HTMAXBUTTON)
        return NativeChromeWindow::MaximizeButton;
    if (hit == HTCLOSE)
        return NativeChromeWindow::CloseButton;
    return NativeChromeWindow::NoCaptionButton;
}

COLORREF nativeColor(const QColor& color)
{
    return RGB(color.red(), color.green(), color.blue());
}
}  // namespace

NativeChromeWindow::NativeChromeWindow(QWindow* parent)
    : QQuickWindow(parent)
{
    setFlags(Qt::Window | Qt::FramelessWindowHint | Qt::WindowSystemMenuHint
             | Qt::WindowMinimizeButtonHint | Qt::WindowMaximizeButtonHint
             | Qt::WindowCloseButtonHint);
    const auto families = QFontDatabase::families();
    m_captionIconFont = families.contains(QStringLiteral("Segoe Fluent Icons"))
                            ? QStringLiteral("Segoe Fluent Icons")
                            : QStringLiteral("Segoe MDL2 Assets");
    connect(this, &QWindow::visibilityChanged, this, [this] {
        emit maximizedChanged();
        if (isVisible())
            applyNativeStyle();
    });
    connect(this, &QWindow::screenChanged, this, [this] {
        applyNativeStyle();
    });
}

bool NativeChromeWindow::maximized() const
{
    return visibility() == QWindow::Maximized;
}

bool NativeChromeWindow::darkMode() const
{
    return m_darkMode;
}

void NativeChromeWindow::setDarkMode(bool darkMode)
{
    if (m_darkMode == darkMode)
        return;
    m_darkMode = darkMode;
    emit darkModeChanged();
    applyNativeStyle();
}

QColor NativeChromeWindow::frameColor() const
{
    return m_frameColor;
}

void NativeChromeWindow::setFrameColor(const QColor& color)
{
    if (m_frameColor == color)
        return;
    m_frameColor = color;
    emit frameColorChanged();
    applyNativeStyle();
}

qreal NativeChromeWindow::titleBarHeight() const
{
    return m_titleBarHeight;
}

qreal NativeChromeWindow::captionButtonWidth() const
{
    return m_captionButtonWidth;
}

QString NativeChromeWindow::captionIconFont() const
{
    return m_captionIconFont;
}

NativeChromeWindow::CaptionButton NativeChromeWindow::hoveredCaptionButton()
    const
{
    return m_hoveredCaptionButton;
}

NativeChromeWindow::CaptionButton NativeChromeWindow::pressedCaptionButton()
    const
{
    return m_pressedCaptionButton;
}

bool NativeChromeWindow::event(QEvent* event)
{
    const auto handled = QQuickWindow::event(event);
    if (event->type() == QEvent::Show || event->type() == QEvent::WinIdChange
        || event->type() == QEvent::ScreenChangeInternal)
        QTimer::singleShot(0, this, &NativeChromeWindow::applyNativeStyle);
    return handled;
}

bool NativeChromeWindow::nativeEvent(const QByteArray& eventType,
                                     void* message,
                                     qintptr* result)
{
    const auto* nativeMessage = static_cast<MSG*>(message);
    if (!nativeMessage || !result)
        return QQuickWindow::nativeEvent(eventType, message, result);
    const auto handle = nativeMessage->hwnd;

    switch (nativeMessage->message)
    {
        case WM_NCCALCSIZE:
            if (nativeMessage->wParam == TRUE)
            {
                auto* parameters = reinterpret_cast<NCCALCSIZE_PARAMS*>(
                    nativeMessage->lParam);
                if (IsZoomed(handle))
                {
                    MONITORINFO monitorInfo{sizeof(MONITORINFO)};
                    const auto monitor
                        = MonitorFromWindow(handle, MONITOR_DEFAULTTONEAREST);
                    if (GetMonitorInfoW(monitor, &monitorInfo))
                        parameters->rgrc[0] = monitorInfo.rcWork;
                }
                *result = 0;
                return true;
            }
            break;
        case WM_GETMINMAXINFO: {
            auto* minMaxInfo
                = reinterpret_cast<MINMAXINFO*>(nativeMessage->lParam);
            const auto dpi = windowDpi(handle);
            minMaxInfo->ptMinTrackSize.x = logicalToNative(minimumWidth(), dpi);
            minMaxInfo->ptMinTrackSize.y
                = logicalToNative(minimumHeight(), dpi);

            MONITORINFO monitorInfo{sizeof(MONITORINFO)};
            const auto monitor
                = MonitorFromWindow(handle, MONITOR_DEFAULTTONEAREST);
            if (GetMonitorInfoW(monitor, &monitorInfo))
            {
                minMaxInfo->ptMaxPosition.x
                    = monitorInfo.rcWork.left - monitorInfo.rcMonitor.left;
                minMaxInfo->ptMaxPosition.y
                    = monitorInfo.rcWork.top - monitorInfo.rcMonitor.top;
                minMaxInfo->ptMaxSize.x
                    = monitorInfo.rcWork.right - monitorInfo.rcWork.left;
                minMaxInfo->ptMaxSize.y
                    = monitorInfo.rcWork.bottom - monitorInfo.rcWork.top;
            }
            *result = 0;
            return true;
        }
        case WM_NCHITTEST: {
            POINT point{GET_X_LPARAM(nativeMessage->lParam),
                        GET_Y_LPARAM(nativeMessage->lParam)};
            ScreenToClient(handle, &point);
            RECT clientRect{};
            GetClientRect(handle, &clientRect);
            const auto dpi = windowDpi(handle);
            const WindowChromeHitTestInput input{
                QSize(clientRect.right - clientRect.left,
                      clientRect.bottom - clientRect.top),
                QPoint(point.x, point.y),
                resizeBorderWidth(dpi),
                logicalToNative(m_titleBarHeight, dpi),
                logicalToNative(m_captionButtonWidth, dpi),
                IsZoomed(handle) != FALSE};
            *result = nativeHit(hitTestWindowChrome(input));
            return true;
        }
        case WM_NCMOUSEMOVE: {
            setHoveredCaptionButton(
                captionButtonForNativeHit(nativeMessage->wParam));
            TRACKMOUSEEVENT tracking{sizeof(TRACKMOUSEEVENT),
                                     TME_LEAVE | TME_NONCLIENT,
                                     handle,
                                     0};
            TrackMouseEvent(&tracking);
            break;
        }
        case WM_NCMOUSELEAVE:
            setHoveredCaptionButton(NoCaptionButton);
            setPressedCaptionButton(NoCaptionButton);
            break;
        case WM_NCLBUTTONDOWN: {
            const auto button
                = captionButtonForNativeHit(nativeMessage->wParam);
            setPressedCaptionButton(button);
            if (button != NoCaptionButton)
            {
                *result = 0;
                return true;
            }
            break;
        }
        case WM_NCLBUTTONUP: {
            const auto button
                = captionButtonForNativeHit(nativeMessage->wParam);
            const auto pressedButton = m_pressedCaptionButton;
            setPressedCaptionButton(NoCaptionButton);
            if (button != pressedButton || button == NoCaptionButton)
                break;

            if (button == MinimizeButton)
                ShowWindow(handle, SW_MINIMIZE);
            else if (button == MaximizeButton)
                ShowWindow(handle, IsZoomed(handle) ? SW_RESTORE : SW_MAXIMIZE);
            else if (button == CloseButton)
                PostMessageW(handle, WM_CLOSE, 0, 0);

            *result = 0;
            return true;
        }
        case WM_SIZE:
            emit maximizedChanged();
            break;
        case WM_DPICHANGED:
            updateChromeMetrics(HIWORD(nativeMessage->wParam));
            applyNativeStyle();
            break;
        default:
            break;
    }
    return QQuickWindow::nativeEvent(eventType, message, result);
}

void NativeChromeWindow::applyNativeStyle()
{
    const auto handle = nativeHandle(this);
    if (!handle)
        return;
    const auto dpi = windowDpi(handle);
    updateChromeMetrics(dpi);

    auto style = GetWindowLongPtrW(handle, GWL_STYLE);
    style |= WS_CAPTION | WS_THICKFRAME | WS_SYSMENU | WS_MINIMIZEBOX
             | WS_MAXIMIZEBOX;
    SetWindowLongPtrW(handle, GWL_STYLE, style);

    const MARGINS frameMargins{1, 1, 1, 1};
    DwmExtendFrameIntoClientArea(handle, &frameMargins);
    const BOOL dark = m_darkMode ? TRUE : FALSE;
    DwmSetWindowAttribute(handle,
                          DWMWA_USE_IMMERSIVE_DARK_MODE,
                          &dark,
                          sizeof(dark));
    const auto cornerPreference = DWMWCP_ROUND;
    DwmSetWindowAttribute(handle,
                          DWMWA_WINDOW_CORNER_PREFERENCE,
                          &cornerPreference,
                          sizeof(cornerPreference));
    if (m_frameColor.isValid())
    {
        const auto borderColor = nativeColor(m_frameColor);
        DwmSetWindowAttribute(handle,
                              DWMWA_BORDER_COLOR,
                              &borderColor,
                              sizeof(borderColor));
    }
    SetWindowPos(handle,
                 nullptr,
                 0,
                 0,
                 0,
                 0,
                 SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER
                     | SWP_NOACTIVATE);
}

void NativeChromeWindow::updateChromeMetrics(UINT dpi)
{
    const auto titleBarHeight
        = nativeToLogical(systemMetricForDpi(SM_CYSIZE, dpi)
                              + systemMetricForDpi(SM_CYFRAME, dpi),
                          dpi);
    const auto captionButtonWidth
        = nativeToLogical(systemMetricForDpi(SM_CXSIZE, dpi)
                              + 2 * systemMetricForDpi(SM_CXFRAME, dpi),
                          dpi);
    if (qFuzzyCompare(m_titleBarHeight, titleBarHeight)
        && qFuzzyCompare(m_captionButtonWidth, captionButtonWidth))
        return;
    m_titleBarHeight = titleBarHeight;
    m_captionButtonWidth = captionButtonWidth;
    emit chromeMetricsChanged();
}

void NativeChromeWindow::setHoveredCaptionButton(CaptionButton button)
{
    if (m_hoveredCaptionButton == button)
        return;
    m_hoveredCaptionButton = button;
    emit hoveredCaptionButtonChanged();
}

void NativeChromeWindow::setPressedCaptionButton(CaptionButton button)
{
    if (m_pressedCaptionButton == button)
        return;
    m_pressedCaptionButton = button;
    emit pressedCaptionButtonChanged();
}

}  // namespace TengdenSimulator::LaunchAgent
