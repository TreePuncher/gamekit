#pragma once

#include <memory>
#include <qsettings.h>
#include <QWidgetAction>
#include <QtWidgets/qwidget.h>
#include <QtWidgets/qmainwindow>
#include <QPushButton>
#include <QtWidgets/qlineedit.h>
#include <QtWidgets/qfiledialog.h>
#include <QtWidgets/qmenubar.h>
#include <QtWidgets/qtabwidget.h>
#include <chrono>

#include "EditorResourceBrowserWidget.hpp"
#include "EditorImport.hpp"
#include "EditorGadgetInterface.hpp"
#include "EditorViewport.hpp"
#include "EditorTextureViewer.hpp"
#include "EditorSelectionContext.hpp"
#include "EditorModelViewerWidget.hpp"


/************************************************************************************************/


namespace FlexKit
{
	class TextureResource;
}

class EditorScriptEngine;
class EditorPrefabEditor;
class EditorProject;
class EditorViewport;
class EditorRenderer;


/************************************************************************************************/


using FlexKit::ResourceList;
using high_resolution_clock	= std::chrono::high_resolution_clock;
using time_point			= high_resolution_clock::time_point;
using duration_t			= std::chrono::duration<double>;


/************************************************************************************************/


struct EditorTextInputMenuItem : public QWidgetAction
{
	EditorTextInputMenuItem() :
		QWidgetAction	{ nullptr },
		button			{ new QPushButton{} }
	{
		QWidget*		widget	= new QWidget{ nullptr };
		QHBoxLayout*	layout	= new QHBoxLayout{};
		input					= new QLineEdit{};

		layout->addWidget(input);
		layout->addWidget(button);
		widget->setLayout(layout);

		setDefaultWidget(widget);
	}

	QPushButton*	button	= nullptr;
	QLineEdit*		input	= nullptr;
};


/************************************************************************************************/

class EditorMainWindow : public QMainWindow
{
	Q_OBJECT

public:
	EditorMainWindow(EditorRenderer& IN_renderer, EditorScriptEngine& scriptEngine, EditorProject& IN_project, QApplication& application, QWidget *parent = Q_NULLPTR);
	~EditorMainWindow();

	void Release();

	void					SetupMenus();

	void					AddImporter(iEditorImportor* importer);
	void					AddExporter(iEditorExporter* exporter);

	void					AddEditorView();
	void					AddInspector();
	void					AddOutputView();
	void					AddModelViewer();
	ResourceBrowserWidget*	AddResourceList();
	void					AddSceneOutliner();
	void					AddTaskManager();

	TextureViewer*			AddTextureViewer(class FlexKit::TextureResource* res = nullptr);
	QTextEdit*				AddTextView();
	DXRenderWindow*			AddViewPort();

	void AddFileAction(const std::string& name, auto&& callable)
	{
		auto action = fileMenu->addAction(name.c_str());
		connect(action, &QAction::triggered, this, callable);
	}

	void AddBuildAction(const std::string& name, auto&& callable)
	{
		auto action = buildMenu->addAction(name.c_str());
		connect(action, &QAction::triggered, this, callable);
	}

	void AddProjectAction(const std::string& name, auto&& callable)
	{
		auto action = projectMenu->addAction(name.c_str());
		connect(action, &QAction::triggered, this, callable);
	}

	void AddProjectInputAction(const std::string& name, auto&& callable)
	{
		auto action	= new EditorTextInputMenuItem{};
		projectMenu->addAction(action);

		action->button->setText(name.c_str());
		connect(action->button, &QPushButton::released, this,
			[action, callable]()
			{
				auto input	= action->input;
				auto text	= input->text().toStdString();
				input->clear();

				callable(text);
			});
	}

	EditorViewport&			Get3DView()			{ return *viewport; }
	SelectionContext&		GetSelectionCtx()	{ return selectionContext; };
	EditorPrefabEditor*		GetPrefabEditor()	{ return prefabEditor.get(); };


	void RegisterGadget(iEditorGadget* gadget);
	
	void CloseEvent(QCloseEvent* event);
	void Close();
	void timerEvent(QTimerEvent* event);
	void showEvent(QShowEvent* event) override {}

	QMenu* GetFileMenu() { return fileMenu; }


public slots:

	void Update();


signals:
	void onClose();

private:
	time_point			frameEnd;
	time_point			frameBegin;

	SelectionContext	selectionContext;
	EditorScriptEngine&	scriptEngine;

	QTabWidget*			tabBar;

	QApplication&		QtApplication;
	EditorProject&		project;
	EditorRenderer&		renderer;

	std::unique_ptr<EditorViewport>		viewport;
	std::unique_ptr<EditorPrefabEditor>	prefabEditor;

	QMenu*			fileMenu	= nullptr;
	QMenu*			editMenu	= nullptr;
	QMenu*			buildMenu	= nullptr;
	QMenu*			projectMenu	= nullptr;
	QMenu*			importMenu	= nullptr;
	QMenu*			exportMenu	= nullptr;
	QMenu*			gadgetMenu	= nullptr;

	QTimer*			frameTimer = nullptr;

	QDockWidget*	top		= nullptr;
	QDockWidget*	left	= nullptr;
	QDockWidget*	right	= nullptr;
	QDockWidget*	bottom	= nullptr;
};


/**********************************************************************

Copyright (c) 2023 Robert May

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
