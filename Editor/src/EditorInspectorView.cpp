#include "PCH.hpp"
#include "EditorInspectorView.hpp"
#include "EditorSelectedPrefabObject.hpp"
#include "EditorSelectionContext.hpp"
#include "EditorViewportScene.hpp"

#include <qtoolbox.h>
#include <qslider.h>
#include <qcombobox.h>
#include <qpainter.h>
#include <qpainterpath.h>


/************************************************************************************************/


ComponentViewPanelContext::ComponentViewPanelContext(QBoxLayout* panel, std::vector<QObject*>& items_out, std::vector<QBoxLayout*>& layouts, EditorInspectorView* IN_inspector)
	: inspector		{ IN_inspector }
	, propertyItems	{ items_out }
{
	layoutStack.push_back(panel);
}


/************************************************************************************************/


QLabel* ComponentViewPanelContext::AddHeader(const std::string txt)
{
	auto label = new QLabel{ txt.c_str() };
	layoutStack.back()->addWidget(label, 0, Qt::AlignHCenter);

	propertyItems.push_back(label);

	return label;
}


/************************************************************************************************/


QLabel* ComponentViewPanelContext::AddText(const std::string txt)
{
	auto label = new QLabel{ txt.c_str() };
	label->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);

	layoutStack.back()->addWidget(label);

	propertyItems.push_back(label);

	return label;
}


/************************************************************************************************/


class FilteredInputBox : public QTextEdit {
	using QTextEdit::QTextEdit;

	virtual  bool eventFilter(QObject *obj, QEvent *event) override
	{

		return false;
	}
};

QTextEdit* ComponentViewPanelContext::AddInputBox(const std::string txt, FieldUpdateCallback update, FieldChangeCallback change)
{
	std::string initial;
	update(initial);

	auto label      = new QLabel{ txt.c_str() };
	auto inputBox   = new FilteredInputBox{ initial.c_str() };

	label->setSizePolicy(QSizePolicy::Policy::Minimum, QSizePolicy::Policy::Minimum);
	inputBox->setSizePolicy(QSizePolicy::Policy::MinimumExpanding, QSizePolicy::Policy::Fixed);
	inputBox->setSizeAdjustPolicy(QAbstractScrollArea::SizeAdjustPolicy::AdjustToContents);
	inputBox->setBaseSize(QSize{ 10, 20 });
	inputBox->setFixedHeight(28);

	inputBox->connect(
		inputBox,
		&QTextEdit::textChanged,
		[=] {
			if (inputBox->hasFocus())
				change(inputBox->toPlainText().toStdString());
		});

	auto timer = new QTimer{ inputBox };

	timer->start(250);
	timer->connect(timer, &QTimer::timeout,
		[=]
		{
			if (inputBox->hasFocus())
				return;

			std::string newText;
			update(newText);

			if(newText != inputBox->toPlainText().toStdString())
				inputBox->setPlainText(newText.c_str());
		});

	PushHorizontalLayout();

	layoutStack.back()->addWidget(label);
	layoutStack.back()->addWidget(inputBox);

	Pop();

	propertyItems.push_back(label);
	propertyItems.push_back(inputBox);
	propertyItems.push_back(timer);

	return inputBox;
}


/************************************************************************************************/



class ColorWidget : public QWidget
{
public:
	ColorWidget() : QWidget{ nullptr }
	{
		brush.setColor(QColor{ QRgb{0xffffffff} });
		brush.setStyle(Qt::BrushStyle::SolidPattern);

		pen.setWidth(3);
	}

	QSize sizeHint() const override
	{
		return QSize(55, 55);
	}

	void paintEvent(QPaintEvent* event) override
	{
		auto color = getColor();
		int32_t r = 0xff * FlexKit::Saturate(color.r);
		int32_t g = 0xff * FlexKit::Saturate(color.g);
		int32_t b = 0xff * FlexKit::Saturate(color.b);
		int32_t a = 0xff * FlexKit::Saturate(color.a);
		brush.setColor(QColor{ r, g, b, a });

		QPainterPath path;
		path.addRoundedRect(QRectF(5, 5, 50, 50), 5, 5);

		QPainter painter(this);
		painter.setPen(pen);
		painter.setBrush(brush);
		painter.drawPath(path);
	}

	void mouseDoubleClickEvent(QMouseEvent* event) override
	{
		clickCallback(this);
	}

	QPen	pen;
	QBrush	brush;

	ColorIconGetColorCallback getColor		= []() -> FlexKit::float4 { return { 1, 1, 1, 1 }; };
	ColorIconGetClickCallback clickCallback = [](auto) {};
};


ColorWidget* ComponentViewPanelContext::AddColorPicker(ColorIconGetColorCallback getColor, ColorIconGetClickCallback clickCallback)
{
	auto colorWidget			= new ColorWidget{};
	colorWidget->getColor		= getColor;
	colorWidget->clickCallback	= clickCallback;

	layoutStack.back()->addWidget(colorWidget);

	return colorWidget;
}


/************************************************************************************************/


QPushButton* ComponentViewPanelContext::AddButton(std::string label, ButtonCallback callback)
{
	auto button = new QPushButton(label.c_str());

	button->connect(
		button,
		&QPushButton::pressed,
		callback);

	layoutStack.back()->addWidget(button);
	propertyItems.push_back(button);

	return button;
}


/************************************************************************************************/


void ComponentViewPanelContext::PushVerticalLayout(std::string groupName, bool pushGroup)
{
	auto layout = new QBoxLayout{ QBoxLayout::Down };
	layout->setAlignment(Qt::AlignTop);
	layout->setSizeConstraint(QLayout::SetFixedSize);

	if(pushGroup)
	{
		auto group  = new QGroupBox{};

		if (groupName.size())
			group->setTitle(groupName.c_str());

		group->setLayout(layout);

		propertyItems.push_back(group);
		layoutStack.back()->addWidget(group);
	}
	else
		layoutStack.back()->addLayout(layout);

	layoutStack.push_back(layout);
}


/************************************************************************************************/


void ComponentViewPanelContext::PushHorizontalLayout(std::string groupName, bool pushGroup)
{
	auto layout = new QBoxLayout{ QBoxLayout::LeftToRight };
	layout->setAlignment(Qt::AlignLeft);

	if(pushGroup)
	{
		auto group  = new QGroupBox{};

		if(groupName.size())
			group->setTitle(groupName.c_str());

		group->setLayout(layout);

		propertyItems.push_back(group);
		layoutStack.back()->addWidget(group);
	}
	else
		layoutStack.back()->addLayout(layout);

	layoutStack.push_back(layout);
}


/************************************************************************************************/


void ComponentViewPanelContext::Pop()
{
	layoutStack.pop_back();
}


/************************************************************************************************/


void ComponentViewPanelContext::Refresh()
{
	inspector->ClearPanel();
}


/************************************************************************************************/


QListWidget* ComponentViewPanelContext::AddList(ListSizeUpdateCallback size, ListContentUpdateCallback content, ListEventCallback evt)
{
	auto list = new QListWidget();

	const auto end = size();
	for (size_t itr = 0; itr < end; ++itr)
	{
		QListWidgetItem* item = new QListWidgetItem;
		content(itr, item);
		list->addItem(item);
	}

	list->setSizePolicy(QSizePolicy::MinimumExpanding, QSizePolicy::Minimum);
	list->setSizeAdjustPolicy(QAbstractScrollArea::AdjustToContents);

	list->connect(list, &QListWidget::itemSelectionChanged, [=]() { evt(list); });
	list->setSelectionMode(QAbstractItemView::SelectionMode::ExtendedSelection);

	auto timer = new QTimer{ list };

	timer->connect(
		timer,
		&QTimer::timeout,
		[=, currentSize = 0]() mutable
		{

			const auto end = size();
			if (currentSize != size())
			{
				list->clear();

				for (size_t itr = 0; itr < end; ++itr)
				{
					QListWidgetItem* item = new QListWidgetItem;
					content(itr, item);
					list->addItem(item);
				}
				currentSize = size();
			}


			timer->start(250);
		});

	timer->start(250);
	layoutStack.back()->addWidget(list);

	propertyItems.push_back(timer);
	propertyItems.push_back(list);


	return list;
}


/************************************************************************************************/


QSlider* ComponentViewPanelContext::AddSliderHorizontal(std::string label, float minValue, float maxValue, SliderUpdateCallback update, SliderEventCallback callback)
{
	QSlider* newSlider = new QSlider{};

	newSlider->setOrientation(Qt::Horizontal);

	newSlider->setValue(0);
	newSlider->setValue(100);


	newSlider->connect(newSlider, &QSlider::valueChanged,
		[minValue, maxValue, callback, newSlider](int tick)
		{
			const float step		= float(maxValue - minValue) / 100;
			const float newValue	= minValue + step * tick;

			callback(newValue);
		});

	auto timer = new QTimer{ newSlider };
	newSlider->connect(
		timer,
		&QTimer::timeout,
		[update, newSlider, minValue, maxValue]()
		{
			float	newValue	= update();
			int		value		= ((newValue - minValue) / (maxValue - minValue)) * 100;
			newSlider->setValue(value);
		});

	timer->start(250);

	layoutStack.back()->addWidget(newSlider);

	return newSlider;
}


/************************************************************************************************/


QSlider* ComponentViewPanelContext::AddSliderVertical(std::string label, float minValue, float maxValue, SliderUpdateCallback update, SliderEventCallback callback)
{
	QSlider* newSlider = new QSlider{};

	newSlider->setOrientation(Qt::Vertical);

	newSlider->setValue(0);
	newSlider->setValue(100);
	newSlider->setTickInterval(1000);

	newSlider->connect(newSlider, &QSlider::valueChanged,
		[minValue, maxValue, callback](int tick)
		{
			const float step		= float(maxValue - minValue) / 1000.0f;
			const float newValue	= minValue + step * tick;

			callback(newValue);
		});

	auto timer = new QTimer{ newSlider };
	newSlider->connect(
		timer,
		&QTimer::timeout,
		[update, newSlider, minValue, maxValue]()
		{
			float	newValue	= update();
			int		value		= ((newValue - minValue) / (maxValue - minValue)) * 1000;
			newSlider->setValue(value);
		});

	timer->start(250);

	layoutStack.back()->addWidget(newSlider);

	return newSlider;
}


/************************************************************************************************/


QComboBox* ComponentViewPanelContext::AddComboBox(std::span<const char*> items, ComboBoxUpdateCallback update, ComboBoxEventCallback onChange)
{
	QComboBox* comboBox = new QComboBox{};

	for (auto item : items)
		comboBox->addItem(item);

	comboBox->setCurrentIndex(update());
	comboBox->connect(comboBox, &QComboBox::currentIndexChanged,
		[onChange, update, comboBox](int item)
		{
			onChange((uint32_t)item);
			comboBox->setCurrentIndex(update());
		});

	layoutStack.back()->addWidget(comboBox);

	return comboBox;
}


/************************************************************************************************/


EditorInspectorView::EditorInspectorView(SelectionContext& IN_selectionContext, QWidget *parent) :
	QWidget				{ parent },
	selectionContext	{ IN_selectionContext },
	menu				{ new QMenuBar{} },
	outerLayout			{ new QVBoxLayout{} },
	scrollArea			{ new QScrollArea{} },
	contentLayout		{ new QVBoxLayout{} },
	contentWidget		{ new QWidget{} },
    timer				{ new QTimer{ this } }
{
	AddMenuItems();

	setLayout(outerLayout);
	outerLayout->addWidget(scrollArea);
	outerLayout->setMenuBar(menu);

	scrollArea->setWidgetResizable(true);
	scrollArea->setAlignment(Qt::AlignLeft | Qt::AlignTop);
	scrollArea->setWidget(contentWidget);
	scrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarPolicy::ScrollBarAsNeeded);
	scrollArea->setVerticalScrollBarPolicy(Qt::ScrollBarPolicy::ScrollBarAsNeeded);

	contentLayout->setSizeConstraint(QLayout::SizeConstraint::SetMinimumSize);
	contentLayout->setAlignment(Qt::AlignLeft | Qt::AlignTop);
	contentWidget->setLayout(contentLayout);
	
	ComponentViewPanelContext context{ contentLayout, propertyItems, properties, this };

	timer->start(100);

	connect(timer, &QTimer::timeout, this, &EditorInspectorView::OnUpdate);

	selectionContext.OnChange.Connect(
		slot,
		[&]()
		{
			ClearPanel();
		});
}


void EditorInspectorView::AddComponent(IEditorComponent& component_ref)
{
	availableComponents.push_back(&component_ref);
}

void EditorInspectorView::AddMenuItems()
{
	auto addComponentMenu = menu->addMenu("Add");
	auto size = availableComponents.size();
	for (int i = 0; i < size; i++)
	{
		auto& component = availableComponents[i];

		if (!component->Constructable())
			continue;

		auto action = addComponentMenu->addAction(component->ComponentName().c_str());
		action->connect(action, &QAction::triggered,
			[&]()
			{
				switch(selectionContext.GetSelectionType())
				{
				case ViewportObjectList_ID:
				{
					ViewportSelection selection = selectionContext.GetSelection<ViewportSelection>();
					struct ViewportPanelContext : public ComponentConstructionContext
					{
						ViewportPanelContext(ViewportSelection& IN_selection) : selection{ IN_selection } {}

						void AddToScene(FlexKit::GameObject& go) final
						{
							selection.scene->scene.AddGameObject(go);
						}

						FlexKit::LayerHandle GetSceneLayer() final
						{
							return selection.scene->physicsLayer;
						}

						uint64_t GetEditorIdentifier() final
						{
							return selection.viewportObjects.front()->objectID;
						}

						ViewportSelection& selection;
					} ctx{ selection };

					if(selection.viewportObjects.size())
						component->Construct(*selection.viewportObjects.front(), ctx);
				}	break;
				case AnimatorObject_ID:
				{
					auto selection = selectionContext.GetSelection<EditorSelectedPrefabObject*>();
					
					struct AnimatorPanelContext : public ComponentConstructionContext
					{
						AnimatorPanelContext(EditorSelectedPrefabObject* IN_obj) : selection{ IN_obj } {}

						void AddToScene(FlexKit::GameObject& gameObject) {}

						FlexKit::LayerHandle GetSceneLayer()
						{
							return selection->layer;
						}

						uint64_t GetEditorIdentifier() final
						{
							return selection->ID;
						}

						EditorSelectedPrefabObject* selection;
					} ctx{ selection };

					if(selection)
						component->Construct(selection->gameObject, ctx);
				}	break;
				default:
					break;
				}
			});
	}
}

FlexKit::ComponentViewBase* EditorInspectorView::ConstructComponent(uint32_t componentID, ViewportGameObject& gameObject, ComponentConstructionContext& ctx)
{
	for (auto& component : availableComponents)
	{
		if (component->ComponentID() == componentID)
			return component->Construct(gameObject, ctx);
	 }

	throw std::runtime_error("Unknown Component");
	return nullptr;
}


/************************************************************************************************/


EditorInspectorView::~EditorInspectorView()
{
}


/************************************************************************************************/


void EditorInspectorView::timerEvent(QTimerEvent*)
{
	OnUpdate();
}


/************************************************************************************************/


void EditorInspectorView::UpdatePropertiesViewportObjectInspector()
{

	auto selection					= selectionContext.GetSelection<ViewportSelection>().viewportObjects.front();
	uint64_t objectID				= selection->objectID;

	auto& gameObject				= selection->gameObject;
	auto gameObjectPropertyCount	= std::distance(gameObject.begin(), gameObject.end());

	if( objectID		!= selectedObject ||
		propertyCount	!= gameObjectPropertyCount)
	{
		menu->setEnabled(true);

		selectedObject  = objectID;
		propertyCount   = gameObjectPropertyCount;

		UpdateUI(gameObject);
	}
}


/************************************************************************************************/


void EditorInspectorView::UpdateAnimatorObjectInspector()
{
	auto selection		= selectionContext.GetSelection<EditorSelectedPrefabObject*>();
	uint64_t objectID	= selection->ID;
	auto& gameObject	= selection->gameObject;

	auto gameObjectPropertyCount = std::distance(gameObject.begin(), gameObject.end());

	if (objectID		!= selectedObject ||
		propertyCount	!= gameObjectPropertyCount)
	{
		selectedObject	= objectID;
		propertyCount	= gameObjectPropertyCount;

		UpdateUI(gameObject);
	}
}


/************************************************************************************************/


void ClearLayout(QLayout* layout)
{
	if (layout == NULL)
		return;
	QLayoutItem* item;
	while ((item = layout->takeAt(0)))
	{
		if (item->layout()) {
			ClearLayout(item->layout());
			item->layout()->setParent(nullptr);
			delete item->layout();
		}
		else if (item->widget()) {
			item->widget()->hide();
			item->widget()->setParent(nullptr);
			delete item->widget();
		}
		else
			delete item;
	}
}


/************************************************************************************************/


void EditorInspectorView::ClearPanel()
{
	if (selectedObject == -1)
		return;

	auto res = findChild<QLabel*>("Nothing Selected");

	auto childCount = contentLayout->children().size();

	propertyItems.clear();

	ClearLayout(contentLayout);

	QLabel* label = new QLabel{};
	label->setText("Nothing Selected");
	label->setObjectName("Nothing Selected");
	label->setAccessibleName("Nothing Selected");
	label->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);

	contentLayout->addWidget(label);

	propertyItems.push_back(label);

	selectedObject	= -1;
	propertyCount	= 0;
}


/************************************************************************************************/


IEditorComponent* EditorInspectorView::FindComponent(uint32_t componentID)
{
	auto res = std::ranges::find_if(availableComponents, [&](auto& i) -> bool { return i->ComponentID() == componentID; });

	return res != availableComponents.end() ? *res : nullptr;
}


/************************************************************************************************/


void EditorInspectorView::UpdateUI(FlexKit::GameObject& gameObject, bool remote)
{
	auto children = contentWidget->children();
	for (auto child : children)
		if (child != contentLayout)
			delete child;

	auto children2 = contentWidget->children();

	properties.clear();
	propertyItems.clear();

	const char* ID		= FlexKit::GetStringID(gameObject);
	const size_t ID_len = strnlen_s(ID, 32);

	QLabel* header = (ID_len) ?
		new QLabel{ QString{"GameObject: %1"}.arg(ID) } :
		new QLabel{ QString{"GameObject#%1"}.arg(selectedObject) };

	header->setObjectName("PropertyItem");

	contentLayout->addWidget(header);
	propertyItems.push_back(header);

	auto* toolBox = new QToolBox{};
	contentLayout->addWidget(toolBox);

	for (auto& componentView : gameObject)
	{
		auto layout		= new QBoxLayout{ QBoxLayout::Down };
		auto scrollable	= new QScrollArea{};

		scrollable->setLayout(layout);
		scrollable->setContextMenuPolicy(Qt::CustomContextMenu);
		
		properties.push_back(layout);
		layout->setObjectName("Properties");
		
		ComponentViewPanelContext context{ layout, propertyItems, properties, this };

		if (auto res = FindComponent(componentView.GetID()); res)
		{
			toolBox->addItem(scrollable, fmt::format("{}", res->ComponentName()).c_str());

			res->Inspect(context, gameObject, componentView.Get_ref(), remote);
		}
		else
		{
			toolBox->addItem(scrollable, fmt::format("Unknown Component: {}", componentView.GetID()).c_str());

			context.PushVerticalLayout(QString{ "Component ID#%1: " }.arg(componentView.GetID()).toStdString(), true);
			context.AddText("No Component Inspector Available");
			context.Pop();
		}

		scrollable->connect(scrollable, &QScrollArea::customContextMenuRequested,
			[=, inspector = context.inspector, &gameObject, component = componentView.Get()](const QPoint& point)
			{
				auto menu			= new QMenu{ tr("Context menu"), scrollable };
				auto removeAction	= new QAction{ "Remove", this };

				menu->connect(removeAction, &QAction::triggered,
					[&, removeAction]()
					{
						gameObject.RemoveView(component);
						menu->removeAction(removeAction);
					});

				menu->addAction(removeAction);
				menu->exec(scrollable->mapToGlobal(point));
			});

		scrollable->setSizePolicy(QSizePolicy{ QSizePolicy::MinimumExpanding,  QSizePolicy::Minimum });
		layout->setSizeConstraint(QLayout::SetMinimumSize);
		layout->setAlignment(Qt::AlignTop);
	}
}


/************************************************************************************************/


void EditorInspectorView::OnUpdate()
{
	switch(selectionContext.GetSelectionType())
	{
	case ViewportObjectList_ID:
		UpdatePropertiesViewportObjectInspector();
		break;
	case AnimatorObject_ID:
		UpdateAnimatorObjectInspector();
		break;
	default:
	{
		ClearPanel();
	}   break;
	};

	timer->start(33);
}


/************************************************************************************************/


/**********************************************************************

Copyright (c) 2021 - 2026 Robert May

Permission is hereby granted, free of charge, to any person obtaining a
copy of this software and associated documentation files (the "Software"),
to deal in the Software without restriction, including without limitation
the rights to use, copy, modify, merge, publish, distribute, sublicense,
and/or sell copies of the Software, and to permit persons to whom the
Software is furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included
in all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS
OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.
IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY
CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,
TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE
SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.

**********************************************************************/
