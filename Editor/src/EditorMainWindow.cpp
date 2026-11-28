#include "PCH.hpp"
#include "EditorMainWindow.hpp"
#include "EditorDXRenderWindow.hpp"
#include "EditorProject.hpp"
#include "EditorPrefabEditor.hpp"
#include "EditorCodeEditor.hpp"
#include "EditorOutputWindow.hpp"
#include "EditorOutliner.hpp"
#include "EditorViewport.hpp"
#include "EditorRenderer.hpp"
#include "EditorUndoRedo.hpp"
#include "EditorTaskManager.hpp"
#include "EditorInspectorView.hpp"

#include <chrono>
#include <print>
#include <QShortcut.h>
#include <QtWidgets/qmenubar.h>


using namespace std::chrono_literals;


/************************************************************************************************/


EditorMainWindow::EditorMainWindow(EditorRenderer& IN_renderer, EditorScriptEngine& IN_scriptEngine, EditorProject& IN_project, QApplication& IN_application, QWidget* parent) :
	QMainWindow		{ parent            },
	QtApplication	{ IN_application    },
	prefabEditor	{ std::make_unique<EditorPrefabEditor>( selectionContext, IN_scriptEngine, IN_renderer, IN_project ) },
	project			{ IN_project        },
	renderer		{ IN_renderer       },
	scriptEngine	{ IN_scriptEngine   },
	viewport		{ std::make_unique<EditorViewport>( IN_renderer, selectionContext, this ) },
	tabBar			{ new QTabWidget{} }
{
	fileMenu	= menuBar()->addMenu("File");
	editMenu	= menuBar()->addMenu("Edit");
	buildMenu	= menuBar()->addMenu("Build");
	projectMenu = menuBar()->addMenu("Project");

	frameTimer = new QTimer{ this };
	connect(frameTimer, &QTimer::timeout, this, &EditorMainWindow::Update);
	frameTimer->setTimerType(Qt::PreciseTimer);
	frameTimer->start(16ms);

	setDockOptions(QMainWindow::AnimatedDocks | QMainWindow::AllowTabbedDocks | QMainWindow::AllowNestedDocks | QMainWindow::VerticalTabs);
	tabPosition(Qt::TopDockWidgetArea);

	QTimer::singleShot(0, this, SLOT(showMaximized()));

	frameEnd	= high_resolution_clock::now();
	frameBegin	= frameEnd;


	AddProjectInputAction("Add Source File",
		[this](const std::string& input)
		{
			project.AddSource(input);
		});

	AddProjectInputAction("Add Header File",
		[this](const std::string& input)
		{
			project.AddHeader(input);
		});

	AddProjectAction("Open Editor",
		[this]()
		{
			project.OpenIDE();
		});

	AddProjectAction("Open Explorer",
		[this]()
		{
			project.OpenExplorer();
		});
}


/************************************************************************************************/


QTextEdit* EditorMainWindow::AddTextView()
{
	auto textDocklet        = new QDockWidget{};
	QTextEdit* textEditor   = new QTextEdit{ textDocklet };

	textDocklet->setWindowTitle("TextEditor");
	textDocklet->setWidget(textEditor);
	textDocklet->setFloating(true);
	textDocklet->show();

	addDockWidget(Qt::RightDockWidgetArea, textDocklet);
	if (right != nullptr)
		tabifyDockWidget(right, textDocklet);

	right = textDocklet;

	return textEditor;
}


/************************************************************************************************/


void EditorMainWindow::AddEditorView()
{
	auto docklet = new QDockWidget{};
	EditorCodeEditor* textEditor = new EditorCodeEditor{ project, scriptEngine ,docklet };

	docklet->setWindowTitle("Code Editor");
	docklet->setWidget(textEditor);
	docklet->show();

	addDockWidget(Qt::RightDockWidgetArea, docklet, Qt::Orientation::Vertical);

	if (right != nullptr)
		tabifyDockWidget(right, docklet);

	right = docklet;
}


/************************************************************************************************/


void EditorMainWindow::AddOutputView()
{
	auto docklet = new QDockWidget{};
	auto* output = new EditorOutputWindow{ docklet };

	docklet->setWindowTitle("Output");
	docklet->setWidget(output);
	docklet->show();
	
	output->SetInputSource([&]() -> const std::string& { return scriptEngine.GetTextBuffer(); }, 0);

	addDockWidget(Qt::RightDockWidgetArea, docklet, Qt::Orientation::Vertical);

	if (right != nullptr)
		tabifyDockWidget(right, docklet);

	right = docklet;
}


/************************************************************************************************/


void EditorMainWindow::SetupMenus()
{
	importMenu	= fileMenu->addMenu("Import");
	exportMenu	= fileMenu->addMenu("Export");

	tabBar->addTab(viewport.get(), "Scene");
	tabBar->addTab(prefabEditor.get(), "Prefab");

	setCentralWidget(tabBar);

	auto viewMenu	= menuBar()->addMenu("View");
	auto Add3DView	= viewMenu->addAction("ViewPort");
	connect(Add3DView, &QAction::triggered, this, &EditorMainWindow::AddViewPort);

	auto AddTextView = viewMenu->addAction("Text Editor");
	connect(AddTextView, &QAction::triggered, this, &EditorMainWindow::AddTextView);

	auto addResourceView = viewMenu->addAction("Resource Browser");
	connect(addResourceView, &QAction::triggered, this, &EditorMainWindow::AddResourceList);

	auto addTextureView = viewMenu->addAction("Texture View");
	connect(addTextureView, &QAction::triggered, this, [&] { AddTextureViewer(); });

	auto addCodeEditor = viewMenu->addAction("Code Editor");
	connect(addCodeEditor, &QAction::triggered, this, [&] { AddEditorView(); });

	auto addTextOutput = viewMenu->addAction("Log Viewer");
	connect(addTextOutput, &QAction::triggered, this, [&] { AddOutputView(); });

	auto addInspector = viewMenu->addAction("Inspector");
	connect(addInspector, &QAction::triggered, this, [&] { AddInspector(); });

	auto addOutliner = viewMenu->addAction("Scene Outliner");
	connect(addOutliner, &QAction::triggered, this, [&] { AddSceneOutliner(); });

	auto addTaskManager = viewMenu->addAction("Task Manager");
	connect(addTaskManager, &QAction::triggered, this, [&] { AddTaskManager(); });

	auto tools = menuBar()->addMenu("Tools");
	gadgetMenu = tools->addMenu("Scripts");

	auto undo = editMenu->addAction("Undo");
	connect(undo, &QAction::triggered, []() { Undo(); });

	auto redo = editMenu->addAction("Redo");
	connect(redo, &QAction::triggered, []() { Redo(); });

	auto undoHotKey = new QShortcut(QKeySequence(tr("Ctrl+Z", "Edit|Undo")), this);
	connect(undoHotKey, &QShortcut::activated, [&]() { Undo(); });

	auto redoHotKey = new QShortcut(QKeySequence(tr("Ctrl+Y", "Edit|Redo")), this);
	connect(redoHotKey, &QShortcut::activated, []() { Redo(); });
}


/************************************************************************************************/


void EditorMainWindow::AddImporter(iEditorImportor* importer)
{
	auto importAction = importMenu->addAction(importer->GetFileTypeName().c_str());

	connect(importAction, &QAction::triggered, this,
		[=]
		{
			auto assetFolder = project.GetAssetsPath();
			const auto importText	= std::string{ "Import " } + importer->GetFileTypeName();
			const auto fileMenuText	= std::string{ "Files (*." } + importer->GetFileExt() + ")";
			const auto fileDir		= QFileDialog::getOpenFileName(this, tr(importText.c_str()), assetFolder.c_str(), fileMenuText.c_str());
			const auto fileStr		= fileDir.toStdString();

			if (fileDir.size() && !importer->Import(fileStr))
			{   // Log Error
				FK_LOG_ERROR("Import Failed!");
			}
		});
}


void EditorMainWindow::AddExporter(iEditorExporter* exporter)
{
	auto exportAction = exportMenu->addAction(exporter->GetFileTypeName().c_str());

	connect(exportAction, &QAction::triggered, this,
		[=]
		{
			const auto exportLabel	= std::string{ "Export" } + exporter->GetFileTypeName();
			const auto fileMenuText	= std::string{ "Files (*." } + exporter->GetFileExt() + ")";
			const auto fileDir		= QFileDialog::getSaveFileName(this, tr(exportLabel.c_str()), QDir::currentPath(), fileMenuText.c_str());
			const auto fileStr		= fileDir.toStdString();

			std::vector<FlexKit::Resource_ptr> selectedResources{};

			for (auto& resource : project.GetResources())
					selectedResources.emplace_back(resource);

			std::sort(
				std::begin(selectedResources),
				std::end(selectedResources),
				[](FlexKit::Resource_ptr& lhs, FlexKit::Resource_ptr& rhs) { return lhs->GetResourceGUID() < rhs->GetResourceGUID(); });

			selectedResources.erase(
				std::unique(
					std::begin(selectedResources),
					std::end(selectedResources)),
				std::end(selectedResources));

			if (fileDir.size() && selectedResources.size() && !exporter->Export(fileStr, selectedResources))
			{   // Log Error
				const auto fileDir = QFileDialog::getOpenFileName(this, tr(exportLabel.c_str()), QDir::currentPath(), fileMenuText.c_str());
				const auto fileStr = fileDir.toStdString();

				FK_LOG_ERROR("Export Failed!");
			}
		});
}


/************************************************************************************************/


void EditorMainWindow::RegisterGadget(iEditorGadget* gadget)
{
	auto gadgetID = gadget->GadgetID();
	auto action = gadgetMenu->addAction(QString(gadgetID.c_str()));

	connect(
		action,
		&QAction::triggered, this,
		[=]
		{
			gadget->Execute();
		});
}


/************************************************************************************************/


DXRenderWindow* EditorMainWindow::AddViewPort()
{
	auto viewPortWidget = renderer.CreateRenderWindow();

	viewPortWidget->ResizeEventHandler =
		[&](DXRenderWindow* renderWindow)
		{
			// TODO: Finish this
			//renderer.DrawRenderWindow(renderWindow);
		};

	auto docklet = new QDockWidget{};
	docklet->setWidget(viewPortWidget);
	docklet->setFeatures(docklet->features());
	docklet->show();

	addDockWidget(Qt::RightDockWidgetArea, docklet);
	if (right != nullptr)
		tabifyDockWidget(right, docklet);

	right = docklet;

	return viewPortWidget;
}


/************************************************************************************************/


ResourceBrowserWidget* EditorMainWindow::AddResourceList()
{
	auto docklet			= new QDockWidget{ this };
	auto resourceBrowser	= new ResourceBrowserWidget(project, *viewport.get(), this);

	resourceBrowser->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
	docklet->setWindowTitle("Resource List");
	docklet->setWidget(resourceBrowser);
	docklet->setFeatures(docklet->features());
	docklet->show();

	addDockWidget(Qt::LeftDockWidgetArea, docklet);
	if (left != nullptr)
		tabifyDockWidget(left, docklet);

	left = docklet;

	return resourceBrowser;
}


/************************************************************************************************/


void EditorMainWindow::AddSceneOutliner()
{
	auto outliner   = new SceneOutliner{ Get3DView(), this};
	auto docklet	= new QDockWidget{ this };
	docklet->setWindowTitle("Outliner");
	docklet->setWidget(outliner);
	docklet->setFeatures(docklet->features());
	docklet->show();

	addDockWidget(Qt::LeftDockWidgetArea, docklet);
	if (left != nullptr)
		tabifyDockWidget(left, docklet);

	left = docklet;
}


/************************************************************************************************/


void EditorMainWindow::AddTaskManager()
{
	auto docklet	= new QDockWidget{ this };
	auto taskList	= new EditorTaskManagerWidget{};

	docklet->setWindowTitle("Task Manager");
	docklet->setWidget(taskList);
	docklet->setFeatures(docklet->features());
	docklet->show();

	addDockWidget(Qt::LeftDockWidgetArea, docklet);
	if (right != nullptr)
		tabifyDockWidget(right, docklet);

	right = docklet;
}


/************************************************************************************************/


void EditorMainWindow::AddModelViewer()
{
	auto docklet        = new QDockWidget{ this };
	auto modelViewer    = new ModelViewerWidget(renderer, this);

	modelViewer->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);

	docklet->setWindowTitle("Model Viewer");
	docklet->setWidget(modelViewer);
	docklet->setFeatures(docklet->features());
	docklet->setFloating(true);
	docklet->show();
}


/************************************************************************************************/


TextureViewer* EditorMainWindow::AddTextureViewer(FlexKit::TextureResource* res)
{
	auto docklet        = new QDockWidget{ this };
	auto textureViewer  = new TextureViewer{ renderer, this };

	docklet->setWidget(textureViewer);
	docklet->setWindowTitle("TextureViewer");
	docklet->setFeatures(docklet->features());
	docklet->setFloating(true);
	docklet->show();
	
	return textureViewer;
}


/************************************************************************************************/


void EditorMainWindow::AddInspector()
{
	auto docklet   = new QDockWidget{ this };
	auto inspector  = new EditorInspectorView{ selectionContext, this };
	docklet->setWidget(inspector);
	docklet->setWindowTitle("Inspector");
	docklet->show();

	addDockWidget(Qt::RightDockWidgetArea, docklet);
	if (right != nullptr)
		tabifyDockWidget(right, docklet);

	right = docklet;
}


/************************************************************************************************/


void EditorMainWindow::CloseEvent(QCloseEvent* event)
{
	QSettings settings("Flex", "Kit");
}


/************************************************************************************************/


void EditorMainWindow::Close()
{
	QtApplication.closeAllWindows();
	QtApplication.quit();
	QtApplication.exit();
}


/************************************************************************************************/


void EditorMainWindow::timerEvent(QTimerEvent* event)
{
	OutputDebugString(L"Hello!\n");
}


/************************************************************************************************/


void EditorMainWindow::Release()
{
	frameTimer->stop();
	viewport.reset();
	prefabEditor.reset();
}


EditorMainWindow::~EditorMainWindow()
{
	Release();
}


/************************************************************************************************/


void EditorMainWindow::Update()
{
	duration_t lastFrameDuration = frameEnd - frameBegin;

	renderer.DrawOneFrame(lastFrameDuration.count());

	frameBegin  = frameEnd;
	frameEnd    = high_resolution_clock::now();
}


/**********************************************************************

Copyright (c) 2019-2024 Robert May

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
