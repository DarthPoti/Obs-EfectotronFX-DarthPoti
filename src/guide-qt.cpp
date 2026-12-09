/*
 * EfectotronFX by DarthPoti - ventana de la guia (Qt)
 * Copyright (C) 2026 DarthPoti
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Una sola ventana con imagen, titulo y texto de cada paso, y botones
 * Atras / Siguiente / Cerrar. Sin Q_OBJECT (no hace falta moc).
 */
#include "guide-qt.h"

#include <QDialog>
#include <QGridLayout>
#include <QMouseEvent>
#include <QTimer>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QMenu>
#include <QAction>
#include <QPixmap>
#include <QPointer>
#include <QPushButton>
#include <QRegularExpression>
#include <QVBoxLayout>
#include <QWidget>
#include <functional>
#include <vector>

namespace {

const int IMG_W = 560;
const int IMG_H = 260;

struct Page {
	QString chip, title, text, image;
};

QString to_html(const QString &plain)
{
	QString h = plain.toHtmlEscaped();
	/* enlaces: https://... o github.com/... */
	static const QRegularExpression url(
		QStringLiteral("((?:https?://|github\\.com/)[A-Za-z0-9._~/%#?=&+-]+[A-Za-z0-9/])"));
	QString out;
	int last = 0;
	auto it = url.globalMatch(h);
	while (it.hasNext()) {
		auto m = it.next();
		QString u = m.captured(1);
		QString href = u.startsWith(QStringLiteral("http")) ? u : QStringLiteral("https://") + u;
		out += h.mid(last, m.capturedStart(1) - last);
		out += QStringLiteral("<a href=\"%1\">%2</a>").arg(href, u);
		last = m.capturedEnd(1);
	}
	out += h.mid(last);
	out.replace(QStringLiteral("\n"), QStringLiteral("<br>"));
	return out;
}

class GuideDialog : public QDialog {
public:
	GuideDialog(QWidget *parent, const mv_guide_labels *l, std::vector<Page> pages, int start)
		: QDialog(parent),
		  pages_(std::move(pages))
	{
		setAttribute(Qt::WA_DeleteOnClose);
		setWindowTitle(QString::fromUtf8(l->window_title));
		setWindowFlag(Qt::WindowContextHelpButtonHint, false);
		doneText_ = QString::fromUtf8(l->done);
		nextText_ = QString::fromUtf8(l->next);

		auto *root = new QVBoxLayout(this);
		root->setContentsMargins(20, 20, 20, 16);
		root->setSpacing(10);

		image_ = new QLabel(this);
		image_->setFixedSize(IMG_W, IMG_H);
		image_->setAlignment(Qt::AlignCenter);
		image_->setStyleSheet(QStringLiteral("QLabel{background:#11161d;border-radius:8px;}"));
		root->addWidget(image_, 0, Qt::AlignHCenter);

		chip_ = new QLabel(this);
		chip_->setStyleSheet(QStringLiteral("QLabel{color:#4a9be0;font-weight:bold;letter-spacing:1px;}"));
		root->addWidget(chip_);

		title_ = new QLabel(this);
		QFont tf = title_->font();
		tf.setPointSizeF(tf.pointSizeF() * 1.45);
		tf.setBold(true);
		title_->setFont(tf);
		title_->setWordWrap(true);
		root->addWidget(title_);

		text_ = new QLabel(this);
		text_->setWordWrap(true);
		text_->setTextFormat(Qt::RichText);
		text_->setOpenExternalLinks(true);
		text_->setTextInteractionFlags(Qt::TextBrowserInteraction);
		text_->setAlignment(Qt::AlignLeft | Qt::AlignTop);
		text_->setFixedWidth(IMG_W);
		text_->setMinimumHeight(150);
		root->addWidget(text_, 1);

		dots_ = new QLabel(this);
		dots_->setAlignment(Qt::AlignCenter);
		dots_->setTextFormat(Qt::RichText);
		root->addWidget(dots_);

		auto *row = new QHBoxLayout();
		auto *footer = new QLabel(QString::fromUtf8(l->footer), this);
		footer->setStyleSheet(QStringLiteral("QLabel{color:#7d8896;}"));
		close_ = new QPushButton(QString::fromUtf8(l->close), this);
		prev_ = new QPushButton(QStringLiteral("← ") + QString::fromUtf8(l->prev), this);
		next_ = new QPushButton(this);
		next_->setDefault(true);
		next_->setAutoDefault(true);
		prev_->setAutoDefault(false);
		close_->setAutoDefault(false);
		row->addWidget(footer);
		row->addStretch(1);
		row->addWidget(close_);
		row->addSpacing(12);
		row->addWidget(prev_);
		row->addWidget(next_);
		root->addLayout(row);

		connect(close_, &QPushButton::clicked, this, &QDialog::close);
		connect(prev_, &QPushButton::clicked, this, [this]() { go(cur_ - 1); });
		connect(next_, &QPushButton::clicked, this, [this]() {
			if (cur_ + 1 >= (int)pages_.size())
				close();
			else
				go(cur_ + 1);
		});

		go(start);
		adjustSize();
		setFixedSize(sizeHint());
	}

	void go(int i)
	{
		if (pages_.empty())
			return;
		if (i < 0)
			i = 0;
		if (i >= (int)pages_.size())
			i = (int)pages_.size() - 1;
		cur_ = i;
		const Page &p = pages_[i];

		QPixmap px;
		if (!p.image.isEmpty() && px.load(p.image)) {
			qreal dpr = devicePixelRatioF();
			px = px.scaled(QSize(IMG_W, IMG_H) * dpr, Qt::KeepAspectRatio, Qt::SmoothTransformation);
			px.setDevicePixelRatio(dpr);
			image_->setPixmap(px);
			image_->show();
		} else {
			image_->clear();
		}
		chip_->setText(p.chip.toUpper());
		chip_->setVisible(!p.chip.isEmpty());
		title_->setText(p.title);
		text_->setText(to_html(p.text));

		QString d;
		for (int k = 0; k < (int)pages_.size(); k++)
			d += k == i ? QStringLiteral("<span style=\"color:#4a9be0;font-size:16px;\">●</span> ")
				    : QStringLiteral("<span style=\"color:#4a5563;font-size:16px;\">●</span> ");
		dots_->setText(d.trimmed());

		bool last = i + 1 >= (int)pages_.size();
		prev_->setEnabled(i > 0);
		next_->setText(last ? doneText_ : nextText_ + QStringLiteral(" →"));
		close_->setVisible(!last);
		next_->setFocus();
	}

protected:
	void keyPressEvent(QKeyEvent *e) override
	{
		if (e->key() == Qt::Key_Left && cur_ > 0) {
			go(cur_ - 1);
			return;
		}
		if (e->key() == Qt::Key_Right && cur_ + 1 < (int)pages_.size()) {
			go(cur_ + 1);
			return;
		}
		QDialog::keyPressEvent(e);
	}

private:
	std::vector<Page> pages_;
	int cur_ = 0;
	QString doneText_, nextText_;
	QLabel *image_, *chip_, *title_, *text_, *dots_;
	QPushButton *close_, *prev_, *next_;
};

QPointer<GuideDialog> g_dialog;

QString u8(const char *s)
{
	return s ? QString::fromUtf8(s) : QString();
}

} // namespace

extern "C" int mv_guide_qt_show(int abi, void *parent, const struct mv_guide_labels *labels,
				const struct mv_guide_page *pages, int count, int start)
{
	if (abi != MV_GUIDE_ABI || !labels || !pages || count <= 0)
		return 0;
	if (g_dialog) {
		g_dialog->go(start);
		g_dialog->raise();
		g_dialog->activateWindow();
		return 1;
	}
	std::vector<Page> v;
	v.reserve((size_t)count);
	for (int i = 0; i < count; i++)
		v.push_back({u8(pages[i].chip), u8(pages[i].title), u8(pages[i].text), u8(pages[i].image)});
	g_dialog = new GuideDialog(static_cast<QWidget *>(parent), labels, std::move(v), start);
	g_dialog->show();
	g_dialog->raise();
	g_dialog->activateWindow();
	return 1;
}

/* ---------- menu Herramientas > CodePoti ---------- */

namespace {
std::vector<QPointer<QAction>> g_actions;
QPointer<QMenu> g_plugin_menu;
}

extern "C" int mv_menu_qt_add(int abi, void *main_window, const char *plugin, const char *label, mv_menu_cb cb,
			      void *data)
{
	if (abi != MV_GUIDE_ABI || !main_window || !plugin || !label || !cb)
		return 0;
	QWidget *mw = static_cast<QWidget *>(main_window);
	QMenu *tools = mw->findChild<QMenu *>(QStringLiteral("menuTools"));
	if (!tools)
		return 0;
	tools->setEnabled(true);
	QMenu *cp = tools->findChild<QMenu *>(QStringLiteral("CodePotiMenu"), Qt::FindDirectChildrenOnly);
	if (!cp) {
		cp = new QMenu(QStringLiteral("CodePoti"), tools);
		cp->setObjectName(QStringLiteral("CodePotiMenu"));
		QList<QAction *> acts = tools->actions();
		if (acts.isEmpty()) {
			tools->addMenu(cp);
		} else {
			tools->insertMenu(acts.first(), cp);
			tools->insertSeparator(acts.first());
		}
	}
	QString name = QString::fromUtf8(plugin);
	QString obj = QStringLiteral("CodePoti.") + name;
	QMenu *sub = cp->findChild<QMenu *>(obj, Qt::FindDirectChildrenOnly);
	if (!sub) {
		sub = new QMenu(name, cp);
		sub->setObjectName(obj);
		/* en orden alfabetico entre los plugins que ya esten */
		QAction *before = nullptr;
		for (QAction *a : cp->actions()) {
			if (a->menu() && a->menu()->title().compare(name, Qt::CaseInsensitive) > 0) {
				before = a;
				break;
			}
		}
		if (before)
			cp->insertMenu(before, sub);
		else
			cp->addMenu(sub);
	}
	g_plugin_menu = sub;
	QAction *act = sub->addAction(QString::fromUtf8(label));
	QObject::connect(act, &QAction::triggered, act, [cb, data]() { cb(data); });
	g_actions.push_back(act);
	return 1;
}

extern "C" void mv_menu_qt_remove_all(void)
{
	for (auto &a : g_actions)
		delete a.data();
	g_actions.clear();
	if (g_plugin_menu) {
		QMenu *cp = qobject_cast<QMenu *>(g_plugin_menu->parent());
		delete g_plugin_menu.data();
		/* si era el ultimo plugin, fuera tambien el submenu CodePoti */
		if (cp && cp->actions().isEmpty())
			delete cp;
	}
}

/* ---------- galeria de efectos ---------- */

namespace {

const int TH_W = 192; /* tira de data/galeria: 24 fotogramas de 192x108 */
const int TH_H = 108;
const int TH_FRAMES = 24;

class Tile : public QWidget {
public:
	Tile(QWidget *parent, int id, const QString &name, const QString &strip) : QWidget(parent), id_(id)
	{
		QVBoxLayout *v = new QVBoxLayout(this);
		v->setContentsMargins(6, 6, 6, 6);
		v->setSpacing(4);
		img_ = new QLabel(this);
		img_->setFixedSize(TH_W + 4, TH_H + 4);
		img_->setAlignment(Qt::AlignCenter);
		name_ = new QLabel(name, this);
		name_->setAlignment(Qt::AlignCenter);
		name_->setWordWrap(true);
		v->addWidget(img_);
		v->addWidget(name_);
		QPixmap all(strip);
		if (!all.isNull()) {
			int n = all.width() / TH_W;
			if (n < 1)
				n = 1;
			for (int i = 0; i < n && i < TH_FRAMES; i++)
				frames_.push_back(all.copy(i * TH_W, 0, TH_W, TH_H));
		}
		set_frame(0);
		set_selected(false);
		setCursor(Qt::PointingHandCursor);
	}
	int id() const { return id_; }
	void set_frame(int f)
	{
		if (!frames_.empty())
			img_->setPixmap(frames_[(size_t)f % frames_.size()]);
	}
	void set_selected(bool on)
	{
		setStyleSheet(on ? QStringLiteral("QWidget{background:#1d2a3a;border-radius:8px;}"
						  "QLabel{color:#ffffff;font-weight:bold;background:transparent;}")
				 : QStringLiteral("QWidget{background:#161c24;border-radius:8px;}"
						  "QLabel{color:#c9d1da;background:transparent;}"));
		img_->setStyleSheet(on ? QStringLiteral("QLabel{border:2px solid #4a9be0;border-radius:6px;}")
				       : QStringLiteral("QLabel{border:2px solid transparent;border-radius:6px;}"));
	}
	std::function<void(Tile *)> on_click, on_double;

protected:
	void mousePressEvent(QMouseEvent *) override
	{
		if (on_click)
			on_click(this);
	}
	void mouseDoubleClickEvent(QMouseEvent *) override
	{
		if (on_double)
			on_double(this);
	}

private:
	int id_;
	QLabel *img_, *name_;
	std::vector<QPixmap> frames_;
};

class GalleryDialog : public QDialog {
public:
	GalleryDialog(QWidget *parent, const mv_gallery_labels *l, const mv_gallery_item *items, int count,
		      mv_gallery_cb cb, void *data)
		: QDialog(parent),
		  cb_(cb),
		  data_(data)
	{
		setAttribute(Qt::WA_DeleteOnClose);
		setWindowTitle(QString::fromUtf8(l->window_title));
		setStyleSheet(QStringLiteral("QDialog{background:#11161d;}"));
		QVBoxLayout *v = new QVBoxLayout(this);
		QLabel *hint = new QLabel(QString::fromUtf8(l->hint), this);
		hint->setWordWrap(true);
		hint->setStyleSheet(QStringLiteral("QLabel{color:#c9d1da;}"));
		v->addWidget(hint);
		QGridLayout *g = new QGridLayout();
		g->setSpacing(8);
		for (int i = 0; i < count; i++) {
			Tile *t = new Tile(this, items[i].id, QString::fromUtf8(items[i].name),
					   items[i].strip ? QString::fromUtf8(items[i].strip) : QString());
			t->on_click = [this](Tile *x) { select(x); };
			t->on_double = [this](Tile *x) {
				select(x);
				apply();
			};
			tiles_.push_back(t);
			g->addWidget(t, i / 5, i % 5);
		}
		v->addLayout(g);
		status_ = new QLabel(this);
		status_->setWordWrap(true);
		status_->setStyleSheet(QStringLiteral("QLabel{color:#4a9be0;font-weight:bold;}"));
		v->addWidget(status_);
		QHBoxLayout *b = new QHBoxLayout();
		QLabel *footer = new QLabel(QString::fromUtf8(l->footer), this);
		footer->setStyleSheet(QStringLiteral("QLabel{color:#7d8896;}"));
		b->addWidget(footer);
		b->addStretch(1);
		QPushButton *close = new QPushButton(QString::fromUtf8(l->close), this);
		apply_ = new QPushButton(QString::fromUtf8(l->apply), this);
		apply_->setDefault(true);
		b->addWidget(close);
		b->addWidget(apply_);
		v->addLayout(b);
		connect(close, &QPushButton::clicked, this, &QDialog::close);
		connect(apply_, &QPushButton::clicked, this, [this]() { apply(); });
		if (!tiles_.empty())
			select(tiles_[0]);
		timer_ = new QTimer(this);
		connect(timer_, &QTimer::timeout, this, [this]() {
			frame_++;
			for (Tile *t : tiles_)
				t->set_frame(frame_);
		});
		timer_->start(1000 / 12);
	}

private:
	void select(Tile *t)
	{
		sel_ = t;
		for (Tile *x : tiles_)
			x->set_selected(x == t);
	}
	void apply()
	{
		if (!sel_ || !cb_)
			return;
		const char *msg = cb_(data_, sel_->id());
		status_->setText(msg ? QString::fromUtf8(msg) : QString());
	}

	mv_gallery_cb cb_;
	void *data_;
	std::vector<Tile *> tiles_;
	Tile *sel_ = nullptr;
	QLabel *status_;
	QPushButton *apply_;
	QTimer *timer_;
	int frame_ = 0;
};

QPointer<GalleryDialog> g_gallery;

} // namespace

extern "C" int mv_gallery_qt_show(int abi, void *parent, const struct mv_gallery_labels *labels,
				  const struct mv_gallery_item *items, int count, mv_gallery_cb cb, void *data)
{
	if (abi != MV_GUIDE_ABI || !labels || !items || count <= 0)
		return 0;
	if (g_gallery) {
		g_gallery->raise();
		g_gallery->activateWindow();
		return 1;
	}
	g_gallery = new GalleryDialog(static_cast<QWidget *>(parent), labels, items, count, cb, data);
	g_gallery->show();
	g_gallery->raise();
	g_gallery->activateWindow();
	return 1;
}

extern "C" void mv_gallery_qt_close(void)
{
	if (g_gallery)
		delete g_gallery.data();
}
