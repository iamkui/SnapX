#ifndef SNAPX_PRESENTATION_COMPONENTS_STANDALONEEVERYTHINGSEARCHWINDOW_H
#define SNAPX_PRESENTATION_COMPONENTS_STANDALONEEVERYTHINGSEARCHWINDOW_H

#include <QIcon>
#include <QObject>
#include <QPointer>

class QScreen;
class QTimer;
class QWidget;

namespace snow_shot::presentation {

class StandaloneEverythingSearchWindow final : public QObject {
    Q_OBJECT

  public:
    explicit StandaloneEverythingSearchWindow(QObject* parent = nullptr);
    ~StandaloneEverythingSearchWindow() override;

    void setWindowIcon(const QIcon& icon);
    void toggle(QScreen* screen = nullptr);
    void show(QScreen* screen = nullptr);
    void close();
    [[nodiscard]] bool isVisible() const;

  protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

  private:
    class ShellWidget;

    void ensureWindow();
    void positionCentered(QScreen* screen);
    void scheduleAutoHide();

    QPointer<ShellWidget> m_shell;
    QTimer* m_blurHideTimer = nullptr;
    QIcon m_windowIcon;
};

} // namespace snow_shot::presentation

#endif // SNAPX_PRESENTATION_COMPONENTS_STANDALONEEVERYTHINGSEARCHWINDOW_H
