#pragma once
#include <QColor>
#include <QObject>
#include <QSettings>
#include <QVariantMap>
#include <QVariantList>
#include "render/RenderStyle.h"
#ifdef CEDAR_PORTAL_THEME
#include <QDBusVariant>
#else
class QDBusVariant;
#endif

class Appearance : public QObject {
  Q_OBJECT
  Q_PROPERTY(QVariantMap colors READ colorPalette NOTIFY changed)
  Q_PROPERTY(qulonglong revision READ revision NOTIFY changed)
  Q_PROPERTY(bool rounded READ rounded NOTIFY changed)
  Q_PROPERTY(QVariantMap themeDocument READ themeDocument NOTIFY changed)
  Q_PROPERTY(QVariantList themeLibrary READ themeLibrary NOTIFY themeLibraryChanged)
  Q_PROPERTY(QVariantList colorRoles READ colorRoles CONSTANT)
  Q_PROPERTY(QString themeError READ themeError NOTIFY themeErrorChanged)
  Q_PROPERTY(QString mode READ mode WRITE setMode NOTIFY changed)
  Q_PROPERTY(
      QString accentName READ accentName WRITE setAccentName NOTIFY changed)
  Q_PROPERTY(QColor accent READ accent NOTIFY changed)
  Q_PROPERTY(bool dark READ dark NOTIFY changed)
  Q_PROPERTY(QColor background READ background NOTIFY changed)
  Q_PROPERTY(QColor panel READ panel NOTIFY changed)
  Q_PROPERTY(QColor raised READ raised NOTIFY changed)
  Q_PROPERTY(QColor border READ border NOTIFY changed)
  Q_PROPERTY(QColor text READ text NOTIFY changed)
  Q_PROPERTY(QColor muted READ muted NOTIFY changed)
  Q_PROPERTY(
      QVariantMap editorSettings READ editorSettings NOTIFY settingsChanged)
public:
  explicit Appearance(QObject *parent = nullptr);
  QString mode() const;
  QString accentName() const;
  QColor accent() const;
  Q_INVOKABLE QColor colorForName(const QString &name) const;
  bool dark() const;
  QColor background() const { return color("ui.background"); }
  QColor panel() const { return color("ui.panel"); }
  QColor raised() const { return color("ui.raised"); }
  QColor border() const { return color("ui.border"); }
  QColor text() const { return color("ui.text"); }
  QColor muted() const { return color("ui.muted"); }
  qulonglong revision() const { return themeRevision; }
  bool rounded() const;
  QVariantMap themeDocument() const;
  QVariantMap colorPalette() const;
  QVariantList themeLibrary() const;
  QVariantList colorRoles() const;
  QString themeError() const { return lastThemeError; }
  Q_INVOKABLE QColor color(const QString &role) const;
  Q_INVOKABLE qreal radius(qreal value) const { return rounded() ? value : 0; }
  Q_INVOKABLE QVariantMap defaultTheme() const;
  Q_INVOKABLE QVariantMap findTheme(const QString &id) const;
  Q_INVOKABLE void beginThemePreview();
  Q_INVOKABLE bool previewTheme(const QVariantMap &document, const QString &mode);
  Q_INVOKABLE void cancelThemePreview();
  Q_INVOKABLE bool applyTheme(const QVariantMap &document, const QString &mode);
  Q_INVOKABLE bool applyBasicAppearance(const QVariantMap &document, const QString &mode);
  Q_INVOKABLE QString saveTheme(const QVariantMap &document, const QString &name, bool duplicate = false);
  Q_INVOKABLE bool deleteTheme(const QString &id);
  Q_INVOKABLE QString importThemeFile(const QString &path);
  Q_INVOKABLE bool exportThemeFile(const QVariantMap &document, const QString &path);
  Q_INVOKABLE bool validColor(const QString &value, bool alpha = false) const;
  Q_INVOKABLE double contrast(const QColor &foreground, const QColor &background) const;
  cl::render::RenderStyle renderStyle() const;
  void setMode(const QString &value);
  Q_INVOKABLE void toggleMode();
  void setAccentName(const QString &value);
  QVariantMap editorSettings() const;
  Q_INVOKABLE void apply(const QString &mode, const QString &accent,
                         const QVariantMap &settings);
  Q_INVOKABLE void resetDefaults();
  Q_INVOKABLE void setStepInterval(int ms);
  Q_INVOKABLE void setSidebarNames(bool visible);
  void synchronize();
  void setSessionMode(const QString &value);
signals:
  void changed();
  void settingsChanged();
  void themeLibraryChanged();
  void themeErrorChanged();

private:
  QSettings settings;
  QString sessionMode;
  qulonglong themeRevision=0;
  mutable QMap<QString,QColor> cachedColors;
  mutable QVariantMap cachedDocument;
  mutable bool cachedDark=false;
  bool previewing = false;
  bool liveThemePreview = false;
  QVariantMap previewDocument;
  QVariantList previewLibrary;
  QString previewMode, lastThemeError;
  QVariantList savedThemes() const;
  void seedBundledThemes();
  bool validateTheme(const QVariantMap &input, QVariantMap &output);
  void storeThemes(const QVariantList &library);
  bool failTheme(const QString &message);

  int portalScheme = 0;
private slots:
#ifdef CEDAR_PORTAL_THEME
  void portalSettingChanged(const QString &group, const QString &key,
                            const QDBusVariant &value);
#endif
private:
  void importLegacy();
};
