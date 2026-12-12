#pragma once
#include "character_glyphs.h"
#include <QDialog>
#include <QWidget>
#include <functional>
class Appearance;
class QListWidget;
class QSpinBox;
class QLineEdit;
class QCheckBox;
class QComboBox;
class QLabel;
class GlyphCanvas final : public QWidget {
public:
 explicit GlyphCanvas(QWidget* parent=nullptr);
 uint32_t mask() const{return bits;}
 void setMask(uint32_t value){if(bits==value)return;bits=value;update();}
 QPointF segmentCenter(int index) const;
 std::function<void(uint32_t)> changed;
protected:
 void paintEvent(QPaintEvent*) override;
 void mousePressEvent(QMouseEvent*) override;
private:
 QTransform transform() const;
 uint32_t bits=0;
};
// Font files contain logical masks, so the same file works with either polarity.
QByteArray characterFontJson(const cl::glyph::Font&);
bool readCharacterFont(const QByteArray&,cl::glyph::Font&,QString& error);
class CharacterRomEditor final : public QDialog {
public:
 CharacterRomEditor(const cl::glyph::Font&,bool low,bool bus,std::function<QString(const cl::glyph::Font&,bool,bool)> apply);
 cl::glyph::Font fontData() const{return draft;}
private:
 void selectCode(int);
 void setGlyph(uint32_t);
 void refresh(bool allCodes=false);
 bool finishHex();
 bool commit();
 cl::glyph::Font draft;
 int code=65;
 bool syncing=false;
 bool inputBus=false;
 std::function<QString(const cl::glyph::Font&,bool,bool)> applyChanges;
 QListWidget* codes;
 QSpinBox* codeBox;
 QLineEdit *character,*hex,*sample;
 GlyphCanvas* canvas;
 std::array<QCheckBox*,17> segments;
 std::array<GlyphCanvas*,12> preview;
 QComboBox *polarity;
 QLabel* message;
};
