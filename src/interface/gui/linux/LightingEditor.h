#pragma once

// The lighting animation editor: the animation being edited, which LightingEditorDialog
// edits through fields and LightingGraph through handles, and the painted graphs.

#include "LightingAnimation.h"
#include <QObject>
#include <QPointer>
#include <QQuickPaintedItem>
#include <QtQml/qqmlregistration.h>

namespace ob::gui {

class LightingEditor : public QObject {
  Q_OBJECT
  QML_ELEMENT

  Q_PROPERTY(QVariantMap animation READ animationVariant NOTIFY changed)
  Q_PROPERTY(bool usesChannels READ usesChannels WRITE setUsesChannels NOTIFY changed)
  Q_PROPERTY(QString wave READ wave WRITE setWave NOTIFY changed)
  Q_PROPERTY(int speedPosition READ speedPosition WRITE setSpeedPosition NOTIFY changed)
  Q_PROPERTY(int speedCount READ speedCount CONSTANT)
  Q_PROPERTY(QStringList palette READ palette NOTIFY changed)
  Q_PROPERTY(int selectedColor READ selectedColor WRITE setSelectedColor NOTIFY changed)
  Q_PROPERTY(QString selectedHex READ selectedHex NOTIFY changed)
  // One map per channel: curve, constant, cycle (breaths, 0 holds still), shift (degrees),
  // low, high, and component (the selected palette color's value).
  Q_PROPERTY(QVariantList channels READ channels NOTIFY changed)
  Q_PROPERTY(bool edited READ edited NOTIFY changed)

public:
  using QObject::QObject;

  Q_INVOKABLE void begin(const QVariantMap& animation, int selectedColor = 0);

  [[nodiscard]] const LightingAnimation& current() const { return animation_; }
  [[nodiscard]] QVariantMap animationVariant() const { return animation_.toVariant(); }
  [[nodiscard]] bool usesChannels() const { return animation_.usesChannels(); }
  void setUsesChannels(bool channels);
  [[nodiscard]] QString wave() const { return animation_.wave; }
  void setWave(const QString& wave);
  [[nodiscard]] int speedPosition() const { return animation_.speedPosition(); }
  void setSpeedPosition(int position);
  [[nodiscard]] static int speedCount() { return static_cast<int>(LightingAnimation::kSpeedOrder.size()); }
  [[nodiscard]] QStringList palette() const { return animation_.palette; }
  [[nodiscard]] int selectedColor() const { return selectedColor_; }
  void setSelectedColor(int color);
  [[nodiscard]] QString selectedHex() const;
  [[nodiscard]] QVariantList channels() const;
  [[nodiscard]] bool edited() const { return animation_ != original_; }

  // Takes six hex digits, with or without '#'; returns false for other text.
  Q_INVOKABLE bool setSelectedHex(const QString& text);
  Q_INVOKABLE void setComponent(int channel, int value);
  Q_INVOKABLE void setCurve(int channel, const QString& curve);
  // A constant channel's level.
  Q_INVOKABLE void setLevel(int channel, int value);
  Q_INVOKABLE void setCycle(int channel, double breaths);
  // A positive step makes the cycle longer, which is a smaller speed.
  Q_INVOKABLE void stepCycle(int channel, int steps);
  Q_INVOKABLE void setShift(int channel, int degrees);
  Q_INVOKABLE void setLow(int channel, int value);
  Q_INVOKABLE void setHigh(int channel, int value);

  // The time window of the graphs, which stays put while a handle is dragged.
  [[nodiscard]] double span() const { return frozenSpan_.value_or(animation_.span()); }
  void freezeSpan(bool frozen);

signals:
  void changed();

private:
  void edit(auto&& change);

  LightingAnimation animation_;
  LightingAnimation original_;
  int selectedColor_ = 0;
  std::optional<double> frozenSpan_;
};

// One channel over time with the handles that edit it, three small channel lines for the
// Lighting panel, or the mixed color strip.
class LightingGraph : public QQuickPaintedItem {
  Q_OBJECT
  QML_ELEMENT

public:
  enum class Kind { Graph, Sparkline, Strip };
  Q_ENUM(Kind)

private:
  // The editor to edit; without one, the graph draws `animation` and takes no input.
  Q_PROPERTY(ob::gui::LightingEditor* editor READ editor WRITE setEditor NOTIFY changed)
  Q_PROPERTY(QVariantMap animation READ animation WRITE setAnimation NOTIFY changed)
  Q_PROPERTY(int channel MEMBER channel_ NOTIFY changed)
  Q_PROPERTY(Kind kind MEMBER kind_ NOTIFY changed)
  // The strip lines up with the graphs' plot area.
  Q_PROPERTY(qreal plotLeading MEMBER plotLeading_ NOTIFY changed)
  Q_PROPERTY(qreal plotTrailing MEMBER plotTrailing_ NOTIFY changed)

public:
  static constexpr qreal kGraphLeading = 26;
  static constexpr qreal kGraphTrailing = 10;

  explicit LightingGraph(QQuickItem* parent = nullptr);

  [[nodiscard]] LightingEditor* editor() const { return editor_; }
  void setEditor(LightingEditor* editor);
  [[nodiscard]] QVariantMap animation() const { return animationMap_; }
  void setAnimation(const QVariantMap& animation);

  void paint(QPainter* painter) override;

signals:
  void changed();

protected:
  void mousePressEvent(QMouseEvent* event) override;
  void mouseMoveEvent(QMouseEvent* event) override;
  void mouseReleaseEvent(QMouseEvent* event) override;

private:
  enum class Handle { none, high, low, level, cycle, shift, point };
  struct HandlePoint {
    Handle handle;
    int color;
    QPointF position;
  };

  [[nodiscard]] const LightingAnimation* shown() const;
  [[nodiscard]] double span() const;
  [[nodiscard]] QRectF plot() const;
  [[nodiscard]] qreal x(double time) const;
  [[nodiscard]] qreal y(double value) const;
  [[nodiscard]] int level(qreal y) const;
  [[nodiscard]] double time(qreal x) const;
  [[nodiscard]] std::vector<HandlePoint> handles() const;
  void move(QPointF point);

  void paintGraph(QPainter* painter);
  void paintSparkline(QPainter* painter);
  void paintStrip(QPainter* painter);
  void callout(QPainter* painter, const QString& text, QPointF point) const;

  QPointer<LightingEditor> editor_;
  QVariantMap animationMap_;
  std::optional<LightingAnimation> animation_;
  int channel_ = 0;
  Kind kind_ = Kind::Graph;
  qreal plotLeading_ = 0;
  qreal plotTrailing_ = 0;
  Handle dragged_ = Handle::none;
  int draggedColor_ = 0;
};

}  // namespace ob::gui
