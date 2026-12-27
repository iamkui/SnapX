#ifndef SNAPX_PRESENTATION_COMPONENTS_STANDALONETRANSLATIONWINDOW_H
#define SNAPX_PRESENTATION_COMPONENTS_STANDALONETRANSLATIONWINDOW_H

#include <QIcon>
#include <QObject>
#include <QPointer>
#include <QRect>

#include <optional>

class QScreen;
class QWidget;
class SnowShotApiClient;
class TranslationPageWidget;
namespace adqt::widgets {
class AdModal;
}

namespace snow_shot::presentation {
class StandaloneTranslationWindow final : public QObject {
    Q_OBJECT
  public:
    explicit StandaloneTranslationWindow(SnowShotApiClient* client, QObject* parent = nullptr);
    ~StandaloneTranslationWindow() override;
    void setWindowIcon(const QIcon& icon);
    void prewarm();
    void showTranslation(const QString& text, QScreen* screen, bool showWarningIfEmpty = true);
    [[nodiscard]] bool isVisible() const;
    void close();

  protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

  private:
    SnowShotApiClient* m_client;
    adqt::widgets::AdModal* m_modal;
    QPointer<TranslationPageWidget> m_page;
    std::optional<QRect> m_lastWindowGeometry;
    QIcon m_windowIcon;
};
} // namespace snow_shot::presentation
#endif
