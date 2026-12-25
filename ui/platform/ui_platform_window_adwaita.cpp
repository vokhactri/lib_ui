// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#include "ui/platform/ui_platform_window_adwaita.h"

#include "base/options.h"
#include "ui/effects/animations.h"
#include "ui/abstract_button.h"
#include "ui/integration.h"
#include "ui/painter.h"
#include "styles/palette.h"
#include "styles/style_widgets.h"

#include <cmath>

namespace Ui::Platform {
namespace {

constexpr auto kButtonOpacity = 0.1;
constexpr auto kButtonOpacityOver = 0.15;
constexpr auto kButtonOpacityDown = 0.3;
constexpr auto kInactiveOpacity = 0.5;
constexpr auto kButtonDuration = crl::time(200);

constexpr auto kOuterLineOpacity = 0.05;
constexpr auto kInnerLineOpacity = 0.07;
constexpr auto kFrameMiddle = 2;

struct ShadowLayer {
	float64 blur = 0.;
	float64 spread = 0.;
	float64 opacity = 0.;
};

constexpr auto kActiveShadow = std::array{
	ShadowLayer{ .blur = 14., .spread = 5., .opacity = 0.15 },
	ShadowLayer{ .blur = 5., .spread = 2., .opacity = 0.1 },
};
constexpr auto kInactiveShadow = std::array{
	ShadowLayer{ .blur = 10., .spread = 5., .opacity = 0.08 },
};

[[nodiscard]] bool IsGnome() {
	return qEnvironmentVariable("XDG_CURRENT_DESKTOP").split(':').contains(
		u"GNOME"_q,
		Qt::CaseInsensitive);
}

base::options::toggle OptionAdwaitaTitle({
	.id = kOptionAdwaitaTitle,
	.name = "GNOME style window title bar",
	.description = "Use the Adwaita title bar, corners and shadow.",
	.defaultValue = IsGnome(),
	.scope = base::options::linux,
	.restartRequired = true,
});

[[nodiscard]] QImage PrepareFrame(gsl::span<const ShadowLayer> layers) {
	const auto ratio = style::DevicePixelRatio();
	const auto radius = float64(st::adwaitaWindowRadius);
	const auto corner = st::adwaitaWindowExtend + st::adwaitaWindowRadius;
	const auto size = (2 * corner + kFrameMiddle) * ratio;
	const auto center = size / 2.;
	const auto innerHalf = kFrameMiddle / 2.;

	auto result = QImage(
		QSize(size, size),
		QImage::Format_ARGB32_Premultiplied);
	result.setDevicePixelRatio(ratio);
	for (auto y = 0; y != size; ++y) {
		const auto line = reinterpret_cast<uint32*>(result.scanLine(y));
		const auto dy = std::max(
			std::abs(y + 0.5 - center) / ratio - innerHalf,
			0.);
		for (auto x = 0; x != size; ++x) {
			const auto dx = std::max(
				std::abs(x + 0.5 - center) / ratio - innerHalf,
				0.);
			const auto distance = std::hypot(dx, dy) - radius;
			const auto beyond = [&](float64 edge) {
				return std::clamp(
					(distance - edge) * ratio + 0.5,
					0.,
					1.);
			};
			const auto outside = beyond(0.);
			const auto lineWidth = float64(st::lineWidth);
			auto light = 1. - kOuterLineOpacity * (1. - beyond(lineWidth));
			for (const auto &layer : layers) {
				const auto spread = style::ConvertScaleExact(layer.spread);
				const auto deviation = style::ConvertScaleExact(layer.blur) / 2.;
				light *= 1. - layer.opacity * 0.5 * std::erfc(
					(distance - spread) / (deviation * M_SQRT2));
			}
			const auto shadow = (1. - light) * outside;
			const auto inner = kInnerLineOpacity
				* beyond(-lineWidth)
				* (1. - outside);
			const auto white = int(base::SafeRound(inner * 255));
			const auto alpha = int(base::SafeRound((shadow + inner) * 255));
			line[x] = qRgba(white, white, white, alpha);
		}
	}
	return result;
}

} // namespace

const char kOptionAdwaitaTitle[] = "adwaita-title";

bool AdwaitaTitleEnabled() {
	static const auto result = OptionAdwaitaTitle.relevant()
		&& OptionAdwaitaTitle.value();
	return result;
}

class AdwaitaTitleButton final : public AbstractButton {
public:
	AdwaitaTitleButton(
		QWidget *parent,
		TitleControl control,
		const style::WindowTitle &st);

	void updateState(
		bool active,
		bool maximized,
		const style::WindowTitle &st);

private:
	void paintEvent(QPaintEvent *e) override;
	void onStateChanged(State was, StateChangeSource source) override;

	[[nodiscard]] float64 currentOpacity() const;
	void paintIcon(QPainter &p, const QColor &color) const;

	const TitleControl _control = TitleControl::Unknown;
	style::color _fg;
	Ui::Animations::Simple _opacityAnimation;
	float64 _opacity = kButtonOpacity;
	bool _active = false;
	bool _maximized = false;

};

AdwaitaTitleButton::AdwaitaTitleButton(
	QWidget *parent,
	TitleControl control,
	const style::WindowTitle &st)
: AbstractButton(parent)
, _control(control)
, _fg(st.fgActive) {
	resize(st::adwaitaTitleButtonWidth, st::adwaitaWindowTitle.height);
}

void AdwaitaTitleButton::updateState(
		bool active,
		bool maximized,
		const style::WindowTitle &st) {
	_active = active;
	_maximized = maximized;
	_fg = st.fgActive;
	update();
}

float64 AdwaitaTitleButton::currentOpacity() const {
	return isDown()
		? kButtonOpacityDown
		: isOver()
		? kButtonOpacityOver
		: kButtonOpacity;
}

void AdwaitaTitleButton::onStateChanged(State was, StateChangeSource source) {
	const auto now = currentOpacity();
	if (_opacity == now) {
		return;
	}
	_opacityAnimation.start(
		[=] { update(); },
		_opacity,
		now,
		kButtonDuration,
		anim::easeOutCubic);
	_opacity = now;
}

void AdwaitaTitleButton::paintEvent(QPaintEvent *e) {
	auto p = QPainter(this);
	if (!_active) {
		p.setOpacity(kInactiveOpacity);
	}
	const auto size = st::adwaitaTitleButtonCircle;
	const auto circle = QRect(
		(width() - size) / 2,
		(height() - size) / 2,
		size,
		size);
	{
		auto hq = PainterHighQualityEnabler(p);
		p.setPen(Qt::NoPen);
		p.setBrush(anim::with_alpha(
			_fg->c,
			_opacityAnimation.value(_opacity)));
		p.drawEllipse(circle);
	}
	const auto icon = st::adwaitaTitleButtonIcon;
	p.translate(circle.topLeft() + QPoint(size - icon, size - icon) / 2);
	paintIcon(p, _fg->c);
}

void AdwaitaTitleButton::paintIcon(QPainter &p, const QColor &color) const {
	const auto unit = st::adwaitaTitleButtonIcon / 16.;
	const auto square = [&](float64 from, float64 till) {
		const auto side = (till - from) * unit;
		auto path = QPainterPath();
		path.addRect(from * unit, from * unit, side, side);
		path.addRect(
			(from + 2) * unit,
			(from + 2) * unit,
			side - 4 * unit,
			side - 4 * unit);
		p.fillPath(path, color);
	};
	auto hq = PainterHighQualityEnabler(p);
	switch (_control) {
	case TitleControl::Minimize:
		p.fillRect(
			QRectF(4 * unit, 10 * unit, 8 * unit, 2 * unit),
			color);
		return;
	case TitleControl::Maximize:
		if (_maximized) {
			square(5., 11.);
		} else {
			square(4., 12.);
		}
		return;
	case TitleControl::Close: {
		p.setPen(QPen(color, 2 * unit, Qt::SolidLine, Qt::FlatCap));
		const auto from = 4.5 * unit;
		const auto till = 11.5 * unit;
		auto path = QPainterPath(QPointF(from, from));
		path.lineTo(till, till);
		path.moveTo(till, from);
		path.lineTo(from, till);
		p.strokePath(path, p.pen());
	} return;
	}
	Unexpected("Control in AdwaitaTitleButton::paintIcon.");
}

object_ptr<AbstractButton> AdwaitaTitleButtons::create(
		not_null<QWidget*> parent,
		TitleControl control,
		const style::WindowTitle &st) {
	auto result = object_ptr<AdwaitaTitleButton>(parent, control, st);
	switch (control) {
	case TitleControl::Minimize: _minimize = result.data(); break;
	case TitleControl::Maximize: _maximizeRestore = result.data(); break;
	case TitleControl::Close: _close = result.data(); break;
	default: Unexpected("Control in AdwaitaTitleButtons::create.");
	}
	return result;
}

void AdwaitaTitleButtons::updateState(
		bool active,
		bool maximized,
		const style::WindowTitle &st) {
	const auto update = [&](
			const QPointer<AdwaitaTitleButton> &button,
			const QString &name) {
		if (button) {
			button->updateState(active, maximized, st);
			button->setAccessibleName(name);
		}
	};
	auto &integration = Ui::Integration::Instance();
	update(_minimize, integration.phraseMinimize());
	update(_maximizeRestore, maximized
		? integration.phraseRestore()
		: integration.phraseMaximize());
	update(_close, integration.phraseButtonClose());
}

int AdwaitaTitleButtons::sideSkip() const {
	return st::adwaitaTitleSideSkip;
}

void AdwaitaWindowFrame::paint(QPainter &p, const QRect &box, bool active) {
	auto &image = active ? _active : _inactive;
	if (image.isNull()) {
		image = active
			? PrepareFrame(kActiveShadow)
			: PrepareFrame(kInactiveShadow);
	}

	const auto ratio = style::DevicePixelRatio();
	const auto extend = st::adwaitaWindowExtend;
	const auto corner = extend + st::adwaitaWindowRadius;
	const auto outer = box.marginsAdded({ extend, extend, extend, extend });
	const auto from = std::array{ 0, corner, corner + kFrameMiddle };
	const auto sizes = std::array{ corner, kFrameMiddle, corner };
	const auto fill = [&](int start, int size) {
		return std::array{ start, start + corner, start + size - corner };
	};
	const auto lefts = fill(outer.x(), outer.width());
	const auto tops = fill(outer.y(), outer.height());
	const auto widths = std::array{
		corner,
		outer.width() - 2 * corner,
		corner,
	};
	const auto heights = std::array{
		corner,
		outer.height() - 2 * corner,
		corner,
	};
	for (auto row = 0; row != 3; ++row) {
		for (auto column = 0; column != 3; ++column) {
			const auto target = QRect(
				lefts[column],
				tops[row],
				widths[column],
				heights[row]);
			if ((row == 1 && column == 1) || target.isEmpty()) {
				continue;
			}
			p.drawImage(target, image, QRect(
				from[column] * ratio,
				from[row] * ratio,
				sizes[column] * ratio,
				sizes[row] * ratio));
		}
	}
}

} // namespace Ui::Platform
