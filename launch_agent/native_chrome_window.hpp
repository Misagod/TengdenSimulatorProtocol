#pragma once

#include <QtQmlIntegration/qqmlintegration.h>

#include <QColor>
#include <QQuickWindow>
#include <QString>

namespace TengdenSimulator::LaunchAgent {

class NativeChromeWindow : public QQuickWindow
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(bool maximized READ maximized NOTIFY maximizedChanged)
    Q_PROPERTY(
        bool darkMode READ darkMode WRITE setDarkMode NOTIFY darkModeChanged)
    Q_PROPERTY(QColor frameColor READ frameColor WRITE setFrameColor NOTIFY
                   frameColorChanged)
    Q_PROPERTY(
        qreal titleBarHeight READ titleBarHeight NOTIFY chromeMetricsChanged)
    Q_PROPERTY(qreal captionButtonWidth READ captionButtonWidth NOTIFY
                   chromeMetricsChanged)
    Q_PROPERTY(QString captionIconFont READ captionIconFont CONSTANT)
    Q_PROPERTY(CaptionButton hoveredCaptionButton READ hoveredCaptionButton
                   NOTIFY hoveredCaptionButtonChanged)
    Q_PROPERTY(CaptionButton pressedCaptionButton READ pressedCaptionButton
                   NOTIFY pressedCaptionButtonChanged)

public:
    enum CaptionButton
    {
        NoCaptionButton,
        MinimizeButton,
        MaximizeButton,
        CloseButton
    };
    Q_ENUM(CaptionButton)

    explicit NativeChromeWindow(QWindow* parent = nullptr);

    bool maximized() const;
    bool darkMode() const;
    void setDarkMode(bool darkMode);
    QColor frameColor() const;
    void setFrameColor(const QColor& color);
    qreal titleBarHeight() const;
    qreal captionButtonWidth() const;
    QString captionIconFont() const;
    CaptionButton hoveredCaptionButton() const;
    CaptionButton pressedCaptionButton() const;

signals:
    void maximizedChanged();
    void darkModeChanged();
    void frameColorChanged();
    void chromeMetricsChanged();
    void hoveredCaptionButtonChanged();
    void pressedCaptionButtonChanged();

protected:
    bool event(QEvent* event) override;
    bool nativeEvent(const QByteArray& eventType,
                     void* message,
                     qintptr* result) override;

private:
    void applyNativeStyle();
    void updateChromeMetrics(unsigned int dpi);
    void setHoveredCaptionButton(CaptionButton button);
    void setPressedCaptionButton(CaptionButton button);

    bool m_darkMode = false;
    QColor m_frameColor;
    qreal m_titleBarHeight = 31.0;
    qreal m_captionButtonWidth = 46.0;
    QString m_captionIconFont;
    CaptionButton m_hoveredCaptionButton = NoCaptionButton;
    CaptionButton m_pressedCaptionButton = NoCaptionButton;
};

}  // namespace TengdenSimulator::LaunchAgent
