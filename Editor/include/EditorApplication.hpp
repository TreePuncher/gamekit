#pragma once

#include <Application.hpp>

#include "EditorDXRenderWindow.hpp"
#include "EditorComponentTable.hpp"
#include "EditorConfig.hpp"
#include "EditorProject.hpp"
#include "EditorMainWindow.hpp"
#include "EditorGLTFImport.hpp"
#include "EditorScriptEngine.hpp"

/************************************************************************************************/


class EditorProjectScriptConnector;
class EditorScriptEngine;
class EditorTaskManager;

class EditorUSDImporter;
class GameResExporter;

class EditorTextureImporter;
using EditorProjectScriptConnector_ptr	= std::unique_ptr<EditorProjectScriptConnector>;
using EditorScriptEngine_ptr			= std::unique_ptr<EditorScriptEngine>;
using EditorGLTFImporter_ptr			= std::unique_ptr<EditorGLTFImporter>;
using EditorUSDImporter_ptr				= std::unique_ptr<EditorUSDImporter>;
using EditorTextureImporter_ptr			= std::unique_ptr<EditorTextureImporter>;
using EditorGameResExporter_ptr			= std::unique_ptr<GameResExporter>;

using FlexKit::FKApplication;

struct EditorOptions
{
	bool skipPrevious = false;
	bool enableAPIDebugging = [] () -> bool
		{
#if _DEBUG
			return true;
#else
			return false;
#endif
		}();
};


class EditorApplication
{
public:
	EditorApplication(QApplication& IN_qtApp, const EditorOptions& ops = {});
	~EditorApplication();

	QApplication&						qtApp;
	QSettings							settings;

	FKApplication						fkApplication;

	EditorProjectScriptConnector_ptr	projectConnector;
	EditorScriptEngine_ptr				scripts;

	EditorProject						project;
	EditorRenderer&						editorRenderer;
	EditorMainWindow					mainWindow;
	EditorComponentTable				components;
	std::unique_ptr<EditorTaskManager>	taskManager;

	EditorGLTFImporter_ptr					gltfImporter;
	EditorUSDImporter_ptr					usdImporter;
	EditorTextureImporter_ptr				textureImporter;
	EditorTextureImporter_ptr				cubeMapImporter;

	EditorGameResExporter_ptr				gameResExporter;

	std::string		currentProjectFile = "";

	inline static	EditorProject* currentProject = nullptr;
	static			EditorProject* GetCurrentProject();
};


/************************************************************************************************/


/**********************************************************************

Copyright (c) 2024 Robert May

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
