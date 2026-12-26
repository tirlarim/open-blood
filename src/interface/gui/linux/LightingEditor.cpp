#include "LightingEditor.h"
#include <QPainter>
#include <QPainterPath>
#include <cmath>

namespace ob::gui {

using namespace Qt::StringLiterals;

namespace {

const std::array kChannelColors{QColor(0xff, 0x45, 0x3a), QColor(0x32, 0xd7, 0x4b), QColor(0x0a, 0x84, 0xff)};
const QColor kChrome(0x10, 0x10, 0x12);

QColor white(const double opacity) { return QColor::fromRgbF(1, 1, 1, static_cast<float>(opacity)); }

QColor faded(QColor color, const double opacity) {
  color.setAlphaF(static_cast<float>(opacity));
  return color;
}

int byte(const int value) { return std::clamp(value, 0, 255); }

int speedForBreaths(const double breaths) { return std::clamp(static_cast<int>(std::lround(128 / breaths)), 1, 255); }

double peakPhase(const LightingChannel& channel) { return channel.curve == u"sawtooth" ? 0.999 : 0.5; }

int degrees(const int phase) { return static_cast<int>(std::lround(phase * 360.0 / 256)); }

QFont smallFont(const bool bold = false) {
  QFont font;
  font.setPixelSize(9);
  font.setWeight(bold ? QFont::DemiBold : QFont::Normal);
  return font;
}

void circle(QPainter* painter, const QPointF point, const QColor& color, const bool large = false) {
  const qreal radius = large ? 6 : 5;
  painter->setPen(QPen(color, 2));
  painter->setBrush(kChrome);
  painter->drawEllipse(point, radius, radius);
}

void diamond(QPainter* painter, const QPointF point, const QColor& color) {
  const QPolygonF shape{{point.x(), point.y() - 6}, {point.x() + 6, point.y()}, {point.x(), point.y() + 6}, {point.x() - 6, point.y()}};
  painter->setPen(QPen(Qt::white, 1.5));
  painter->setBrush(color);
  painter->drawPolygon(shape);
}

// Text centred on a point, or ending or starting at it.
void label(QPainter* painter, const QString& text, const QPointF point, const Qt::Alignment alignment = Qt::AlignCenter) {
  const QRectF box(point.x() - 200, point.y() - 10, 400, 20);
  QRectF anchored = box;
  if (alignment & Qt::AlignRight) {
    anchored = QRectF(point.x() - 400, point.y() - 10, 400, 20);
  } else if (alignment & Qt::AlignLeft) {
    anchored = QRectF(point.x(), point.y() - 10, 400, 20);
  }
  painter->drawText(anchored, static_cast<int>(alignment | Qt::AlignVCenter), text);
}

}  // namespace

void LightingEditor::begin(const QVariantMap& animation, const int selectedColor) {
  if (const auto parsed = LightingAnimation::fromVariant(animation)) {
    animation_ = *parsed;
    original_ = *parsed;
  }
  selectedColor_ = std::clamp(selectedColor, 0, std::max<int>(0, static_cast<int>(animation_.palette.size()) - 1));
  frozenSpan_.reset();
  emit changed();
}

void LightingEditor::edit(auto&& change) {
  change();
  emit changed();
}

void LightingEditor::setUsesChannels(const bool channels) {
  edit([&] { animation_.wave = channels ? LightingAnimation::kChannelWave.toString() : LightingAnimation::kFade.toString(); });
}

void LightingEditor::setWave(const QString& wave) {
  edit([&] { animation_.wave = wave; });
}

void LightingEditor::setSpeedPosition(const int position) {
  edit([&] { animation_.setSpeedPosition(position); });
}

void LightingEditor::setSelectedColor(const int color) {
  if (color >= 0 && color < animation_.palette.size()) {
    edit([&] { selectedColor_ = color; });
  }
}

QString LightingEditor::selectedHex() const {
  return selectedColor_ < animation_.palette.size() ? animation_.palette[selectedColor_].toUpper() : QString();
}

QVariantList LightingEditor::channels() const {
  QVariantList result;
  for (int index = 0; index < 3; ++index) {
    const auto& channel = animation_.channels[static_cast<std::size_t>(index)];
    result.append(QVariantMap{
        {u"curve"_s, channel.curve},
        {u"constant"_s, channel.curve == u"constant"},
        {u"cycle"_s, channel.speed == 0 ? 0.0 : std::round(channel.cycleBreaths() * 10) / 10},
        {u"shift"_s, degrees(channel.phase)},
        {u"low"_s, channel.low},
        {u"high"_s, channel.high},
        {u"component"_s, static_cast<int>(animation_.component(selectedColor_, index))},
    });
  }
  return result;
}

bool LightingEditor::setSelectedHex(const QString& text) {
  auto hex = text.trimmed().toLower();
  hex.remove(u'#');
  bool ok = false;
  hex.toInt(&ok, 16);
  if (hex.size() != 6 || !ok || selectedColor_ >= animation_.palette.size()) {
    return false;
  }
  edit([&] { animation_.palette[selectedColor_] = hex; });
  return true;
}

void LightingEditor::setComponent(const int channel, const int value) {
  edit([&] { animation_.setComponent(selectedColor_, channel, value); });
}

void LightingEditor::setCurve(const int channel, const QString& curve) {
  edit([&] { animation_.channels.at(static_cast<std::size_t>(channel)).curve = curve; });
}

void LightingEditor::setLevel(const int channel, const int value) {
  edit([&] {
    auto& settings = animation_.channels.at(static_cast<std::size_t>(channel));
    settings.high = byte(value);
    settings.low = byte(value);
  });
}

void LightingEditor::setCycle(const int channel, const double breaths) {
  edit([&] { animation_.channels.at(static_cast<std::size_t>(channel)).speed = breaths <= 0 ? 0 : speedForBreaths(breaths); });
}

void LightingEditor::stepCycle(const int channel, const int steps) {
  edit([&] {
    auto& speed = animation_.channels.at(static_cast<std::size_t>(channel)).speed;
    speed = byte(speed - steps);
  });
}

void LightingEditor::setShift(const int channel, const int value) {
  edit([&] {
    const int wrapped = (value % 360 + 360) % 360;
    animation_.channels.at(static_cast<std::size_t>(channel)).phase = static_cast<int>(std::lround(wrapped * 256.0 / 360)) & 255;
  });
}

void LightingEditor::setLow(const int channel, const int value) {
  edit([&] { animation_.channels.at(static_cast<std::size_t>(channel)).low = byte(value); });
}

void LightingEditor::setHigh(const int channel, const int value) {
  edit([&] { animation_.channels.at(static_cast<std::size_t>(channel)).high = byte(value); });
}

void LightingEditor::freezeSpan(const bool frozen) {
  frozenSpan_ = frozen ? std::optional(animation_.span()) : std::nullopt;
  emit changed();
}

LightingGraph::LightingGraph(QQuickItem* parent) : QQuickPaintedItem(parent) {
  setAntialiasing(true);
  connect(this, &LightingGraph::changed, this, [this] {
    setAcceptedMouseButtons(editor_ && kind_ == Kind::Graph ? Qt::LeftButton : Qt::NoButton);
    update();
  });
}

void LightingGraph::setEditor(LightingEditor* editor) {
  if (editor_ == editor) {
    return;
  }
  if (editor_) {
    disconnect(editor_, nullptr, this, nullptr);
  }
  editor_ = editor;
  if (editor_) {
    connect(editor_, &LightingEditor::changed, this, [this] { update(); });
  }
  emit changed();
}

void LightingGraph::setAnimation(const QVariantMap& animation) {
  if (animationMap_ == animation) {
    return;
  }
  animationMap_ = animation;
  animation_ = LightingAnimation::fromVariant(animation);
  emit changed();
}

const LightingAnimation* LightingGraph::shown() const {
  if (editor_) {
    return &editor_->current();
  }
  return animation_ ? &*animation_ : nullptr;
}

double LightingGraph::span() const {
  if (editor_) {
    return editor_->span();
  }
  return animation_ ? animation_->span() : 1;
}

void LightingGraph::paint(QPainter* painter) {
  if (!shown()) {
    return;
  }
  painter->setRenderHint(QPainter::Antialiasing);
  switch (kind_) {
  case Kind::Graph: paintGraph(painter); break;
  case Kind::Sparkline: paintSparkline(painter); break;
  case Kind::Strip: paintStrip(painter); break;
  }
}

QRectF LightingGraph::plot() const {
  const qreal top = shown() && shown()->usesChannels() ? 20 : 8;
  return {kGraphLeading, top, width() - kGraphLeading - kGraphTrailing, height() - top - 16};
}

qreal LightingGraph::x(const double time) const { return plot().left() + plot().width() * time / span(); }
qreal LightingGraph::y(const double value) const { return plot().bottom() - plot().height() * value / 255; }

int LightingGraph::level(const qreal y) const {
  return byte(static_cast<int>(std::lround(255 * (plot().bottom() - y) / plot().height())));
}

double LightingGraph::time(const qreal x) const {
  return std::clamp((x - plot().left()) / plot().width() * span(), 0.0, span());
}

std::vector<LightingGraph::HandlePoint> LightingGraph::handles() const {
  const auto& animation = *shown();
  const auto area = plot();
  std::vector<HandlePoint> result;
  if (!animation.usesChannels()) {
    for (int color = 0; color < animation.palette.size(); ++color) {
      result.push_back({Handle::point, color, {x(color), y(animation.component(color, channel_))}});
    }
    return result;
  }
  const auto& settings = animation.channels[static_cast<std::size_t>(channel_)];
  if (settings.curve == u"constant") {
    return {{Handle::level, 0, {area.right(), y(settings.high)}}};
  }
  result.push_back({Handle::high, 0, {area.right(), y(settings.high)}});
  result.push_back({Handle::low, 0, {area.right(), y(settings.low)}});
  if (settings.speed > 0) {
    result.push_back({Handle::cycle, 0, {x(std::min(settings.cycleBreaths(), span())), area.top() - 12}});
    const double peak = animation.peak(channel_);
    result.push_back({Handle::shift, 0, {x(peak), y(animation.value(channel_, peak))}});
  }
  return result;
}

void LightingGraph::mousePressEvent(QMouseEvent* event) {
  if (!editor_ || kind_ != Kind::Graph) {
    event->ignore();
    return;
  }
  const auto point = event->position();
  qreal nearest = 12;
  dragged_ = Handle::none;
  for (const auto& handle : handles()) {
    if (const qreal distance = std::hypot(handle.position.x() - point.x(), handle.position.y() - point.y()); distance <= nearest) {
      nearest = distance;
      dragged_ = handle.handle;
      draggedColor_ = handle.color;
    }
  }
  if (dragged_ == Handle::none) {
    event->ignore();
    return;
  }
  editor_->freezeSpan(true);
  if (dragged_ == Handle::point) {
    editor_->setSelectedColor(draggedColor_);
  }
  move(point);
}

void LightingGraph::mouseMoveEvent(QMouseEvent* event) {
  if (dragged_ != Handle::none) {
    move(event->position());
  }
}

void LightingGraph::mouseReleaseEvent(QMouseEvent*) {
  if (dragged_ != Handle::none) {
    dragged_ = Handle::none;
    if (editor_) {
      editor_->freezeSpan(false);
    }
  }
}

void LightingGraph::move(const QPointF point) {
  if (!editor_) {
    return;
  }
  const auto& settings = editor_->current().channels[static_cast<std::size_t>(channel_)];
  switch (dragged_) {
  case Handle::high: editor_->setHigh(channel_, level(point.y())); break;
  case Handle::low: editor_->setLow(channel_, level(point.y())); break;
  case Handle::level: editor_->setLevel(channel_, level(point.y())); break;
  case Handle::cycle: editor_->setCycle(channel_, std::max(time(point.x()), 0.5)); break;
  case Handle::shift: {
    const double phase = (peakPhase(settings) - time(point.x()) / settings.cycleBreaths()) * 256;
    editor_->setShift(channel_, degrees((static_cast<int>(std::lround(phase)) % 256 + 256) % 256));
    break;
  }
  case Handle::point: editor_->setComponent(channel_, level(point.y())); break;
  case Handle::none: break;
  }
}

void LightingGraph::paintGraph(QPainter* painter) {
  const auto& animation = *shown();
  const auto area = plot();
  const auto color = kChannelColors[static_cast<std::size_t>(channel_)];
  const bool palette = !animation.usesChannels();
  const double window = span();

  // Grid and axes. The palette marks colors; channels mark breaths.
  painter->setFont(smallFont());
  const int labelStep = window > 8 ? 2 : 1;
  const int last = static_cast<int>(window);
  for (int mark = 0; mark <= last; ++mark) {
    painter->setPen(QPen(white(mark == 0 ? 0.25 : 0.07), 1));
    painter->drawLine(QPointF(x(mark), area.top()), QPointF(x(mark), area.bottom()));
    QString text;
    if (palette) {
      text = mark < animation.palette.size() ? QString::number(mark + 1) : QString();
    } else if (mark % labelStep == 0) {
      text = mark == last ? u"%1 breaths"_s.arg(mark) : QString::number(mark);
    }
    painter->setPen(white(0.5));
    label(painter, text, {x(mark), area.bottom() + 9}, mark == last ? Qt::AlignRight : Qt::AlignHCenter);
  }
  for (const int value : {0, 255}) {
    label(painter, QString::number(value), {area.left() - 13, y(value)});
  }

  // The curve.
  constexpr int samples = 500;
  QPainterPath curve;
  QPainterPath fill(QPointF(area.left(), area.bottom()));
  for (int step = 0; step <= samples; ++step) {
    const double at = window * step / samples;
    const QPointF point(x(at), y(animation.value(channel_, at)));
    step == 0 ? curve.moveTo(point) : curve.lineTo(point);
    fill.lineTo(point);
  }
  fill.lineTo(area.right(), area.bottom());
  fill.closeSubpath();
  QLinearGradient gradient(0, area.top(), 0, area.bottom());
  gradient.setColorAt(0, faded(color, 0.35));
  gradient.setColorAt(1, faded(color, 0.03));
  painter->fillPath(fill, gradient);
  painter->strokePath(curve, QPen(color, 2));

  const auto& settings = animation.channels[static_cast<std::size_t>(channel_)];
  const int selected = editor_ ? editor_->selectedColor() : -1;
  for (const auto& [handle, index, point] : handles()) {
    switch (handle) {
    case Handle::point:
      circle(painter, point, index == selected ? Qt::white : color, index == selected);
      if (dragged_ == Handle::point && draggedColor_ == index) {
        callout(painter, u"Color %1: %2"_s.arg(index + 1).arg(static_cast<int>(animation.component(index, channel_))), point);
      }
      break;
    case Handle::high:
    case Handle::low:
    case Handle::level: {
      painter->setPen(QPen(white(0.35), 1, Qt::CustomDashLine));
      auto pen = painter->pen();
      pen.setDashPattern({3, 3});
      painter->setPen(pen);
      painter->drawLine(QPointF(area.left(), point.y()), QPointF(area.right(), point.y()));
      circle(painter, point, Qt::white);
      const QString name = handle == Handle::high ? u"High"_s : handle == Handle::low ? u"Low"_s : u"Level"_s;
      painter->setFont(smallFont());
      painter->setPen(white(0.6));
      label(painter, name, {area.right() - 12, point.y() + (handle == Handle::high ? 9 : -9)}, Qt::AlignRight);
      if (dragged_ == handle) {
        callout(painter, u"%1 %2"_s.arg(name).arg(handle == Handle::low ? settings.low : settings.high), point);
      }
      break;
    }
    case Handle::cycle: {
      painter->setPen(QPen(faded(color, 0.8), 1.5));
      painter->setBrush(Qt::NoBrush);
      painter->drawPolyline(QPolygonF{{area.left(), point.y() + 4}, {area.left(), point.y()}, point});
      circle(painter, point, color);
      painter->setFont(smallFont(true));
      painter->setPen(color);
      label(painter, u"1 cycle"_s, {point.x() + 9, point.y()}, Qt::AlignLeft);
      if (dragged_ == handle) {
        callout(painter, u"%1 breaths"_s.arg(std::round(settings.cycleBreaths() * 10) / 10), point);
      }
      break;
    }
    case Handle::shift:
      diamond(painter, point, color);
      if (dragged_ == handle) {
        callout(painter, u"Shift %1°"_s.arg(degrees(settings.phase)), point);
      }
      break;
    case Handle::none: break;
    }
  }
}

// The dragged value in a bubble above the handle, or below it near the top.
void LightingGraph::callout(QPainter* painter, const QString& text, const QPointF point) const {
  QFont font;
  font.setPixelSize(10);
  font.setWeight(QFont::DemiBold);
  painter->setFont(font);
  const QFontMetricsF metrics(font);
  const qreal boxWidth = metrics.horizontalAdvance(text) + 12;
  const qreal boxHeight = metrics.height() + 6;
  const qreal left = std::clamp(point.x() - boxWidth / 2, 0.0, width() - boxWidth);
  const qreal above = point.y() - boxHeight - 10;
  const QRectF box(left, above >= 0 ? above : point.y() + 10, boxWidth, boxHeight);
  painter->setPen(Qt::NoPen);
  painter->setBrush(Qt::white);
  painter->drawRoundedRect(box, 5, 5);
  painter->setPen(Qt::black);
  painter->drawText(box, Qt::AlignCenter, text);
}

void LightingGraph::paintSparkline(QPainter* painter) {
  const auto& animation = *shown();
  const double window = span();
  for (int channel = 0; channel < 3; ++channel) {
    QPainterPath path;
    for (int step = 0; step <= 120; ++step) {
      const QPointF point(width() * step / 120, (height() - 2) * (1 - animation.value(channel, window * step / 120) / 255) + 1);
      step == 0 ? path.moveTo(point) : path.lineTo(point);
    }
    painter->strokePath(path, QPen(kChannelColors[static_cast<std::size_t>(channel)], 1.5));
  }
}

void LightingGraph::paintStrip(QPainter* painter) {
  const auto& animation = *shown();
  const QRectF area(plotLeading_, 0, width() - plotLeading_ - plotTrailing_, height());
  const double window = span();
  QPainterPath rounded;
  rounded.addRoundedRect(area, 4, 4);
  painter->save();
  painter->setClipPath(rounded);
  constexpr int samples = 300;
  for (int step = 0; step < samples; ++step) {
    const double at = window * step / samples;
    const QColor color(byte(static_cast<int>(animation.value(0, at))), byte(static_cast<int>(animation.value(1, at))),
                       byte(static_cast<int>(animation.value(2, at))));
    painter->fillRect(QRectF(area.left() + area.width() * step / samples, area.top(), area.width() / samples + 0.5, area.height()),
                      color);
  }
  painter->restore();
  painter->setPen(QPen(white(0.15), 1));
  painter->setBrush(Qt::NoBrush);
  painter->drawRoundedRect(area.adjusted(0.5, 0.5, -0.5, -0.5), 4, 4);
}

}  // namespace ob::gui
