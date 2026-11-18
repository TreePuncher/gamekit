#include "PCH.hpp"

#include "EditorDXRenderWindow.hpp"
#include "EditorMainWindow.hpp"
#include "EditorApplication.hpp"
#include "EditorPlayer.hpp"
#include <print>

int EditorMain(int argc, char* argv[])
{
	try
	{
	    auto seed = std::chrono::high_resolution_clock::now().time_since_epoch().count();
	    srand(seed);

	    auto qtApplication	= std::make_unique<QApplication>(argc, argv);
	    auto editor			= std::make_unique<EditorApplication>(*qtApplication);

	    auto& memory = editor->fkApplication.GetCore().GetBlockMemory();
	    auto ret = qtApplication->exec();
	    editor.reset();

    #ifdef _DEBUG
		    std::print("Editor Memory Stats\n");
		    PrintBlockStatus(&memory);
    #endif
			return ret;
	}
	catch (std::runtime_error exception)
	{
		FK_LOG_ERROR(exception.what());
		return -1;
	}
	catch (...)
	{
		FK_LOG_ERROR("Unknown exception thrown!");
		return -3;
	}
	return -2;
}

enum class ApplicationMode
{
	Editor,
	Player
};

int main(int argc, char* argv[])
{
	ApplicationMode mode = ApplicationMode::Editor;
	 
	for (int i = 0; i < argc; i++)
	{
		std::string_view arg{ argv[i] };

		if (arg == "--player")
			mode = ApplicationMode::Player;
	}

	switch (mode)
	{
	case ApplicationMode::Editor:
		return EditorMain(argc, argv);
	case ApplicationMode::Player:
		return PlayerMain(argc, argv);
	}

	return -1;
}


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
