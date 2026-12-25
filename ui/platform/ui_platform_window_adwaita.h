// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#pragma once

#include "ui/platform/ui_platform_window_title.h"

namespace Ui::Platform {

extern const char kOptionAdwaitaTitle[];

[[nodiscard]] bool AdwaitaTitleEnabled();

class AdwaitaTitleButton;

class AdwaitaTitleButtons final : public AbstractTitleButtons {
public:
	object_ptr<AbstractButton> create(
		not_null<QWidget*> parent,
		TitleControl control,
		const style::WindowTitle &st) override;
	void updateState(
		bool active,
		bool maximized,
		const style::WindowTitle &st) override;
	void notifySynteticOver(TitleControl control, bool over) override {
	}
	int sideSkip() const override;

private:
	QPointer<AdwaitaTitleButton> _minimize;
	QPointer<AdwaitaTitleButton> _maximizeRestore;
	QPointer<AdwaitaTitleButton> _close;

};

class AdwaitaWindowFrame final {
public:
	void paint(QPainter &p, const QRect &box, bool active);

private:
	QImage _active;
	QImage _inactive;

};

} // namespace Ui::Platform
