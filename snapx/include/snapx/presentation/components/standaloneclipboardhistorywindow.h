#ifndef SNAPX_PRESENTATION_COMPONENTS_STANDALONECLIPBOARDHISTORYWINDOW_H
#define SNAPX_PRESENTATION_COMPONENTS_STANDALONECLIPBOARDHISTORYWINDOW_H

#include <QIcon>
#include <QObject>
#include <QPointer>
#include <QVector>

class ClipboardHistoryPageWidget;
class QScreen;
class QTimer;
class QWidget;

namespace snow_shot::presentation {

class StandaloneClipboardHistoryWindow final : public QObject {
    Q_OBJECT

  public:
    explicit StandaloneClipboardHistoryWindow(QObject* parent = nullptr);
    ~StandaloneClipboardHistoryWindow() override;

    void setWindowIcon(const QIcon& icon);
    void prewarm();
    void trimMemory();
    void toggle(QScreen* screen = nullptr);
    void show(QScreen* screen = nullptr);
    void close();
    [[nodiscard]] bool isVisible() const;

  signals:
    void pinRequested();

  protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

  private:
    void ensureWindow();
    void capturePreviousForegroundWindow();
    void pasteIntoPreviousWindow(bool performPaste);
    void positionNearCursor(QScreen* screen);
    void scheduleAutoHide();

    QPointer<QWidget> m_frameWindow;
    QPointer<ClipboardHistoryPageWidget> m_page;
    QTimer* m_blurHideTimer = nullptr;
    QIcon m_windowIcon;
    bool m_pinned = false;
    bool m_draggingOut = false;
    quintptr m_previousForegroundHwnd = 0;
};

} // namespace snow_shot::presentation

#endif // SNAPX_PRESENTATION_COMPONENTS_STANDALONECLIPBOARDHISTORYWINDOW_H
