#pragma once
#include <QtWidgets/QWidget>
#include <functional>
#include <memory>
#include <string>
#include <vector>
#include <cstdlib>
#include <mutex>
#include <deque>
#include <boost/optional.hpp>
#include <ThreadUtilities.hpp>
#include "ui_TaskManager.h"

enum class TaskState
{
	Submitted,
	Running,
	Error,
	Completed
};

class EditorTask : public std::enable_shared_from_this<EditorTask>
{
public:
	void AddNextTask(std::shared_ptr<EditorTask>& task);

	void		SetTask(FlexKit::iWork& work);
	void		SetName(std::string&& newName);
	void		SetDescription(std::string&& newDescription);
	std::string GetName() const;
	std::string GetDescription() const;
	void		MarkStarted();
	void		MarkDone();

	FlexKit::iWork* workItem = nullptr;

private:
	void OnCompletion();
	TaskState state = TaskState::Submitted;

	uint32_t	id				= rand();
	std::string name			= "Un-named task";
	std::string description		= "Describe me please!";
	std::string message			= "";
	
	std::atomic_uint			launchCounter = 0;
	std::mutex m;
};

class EditorTaskManagerWidget : public QWidget
{
	Q_OBJECT
public:

	EditorTaskManagerWidget(QWidget* parent = Q_NULLPTR);
	~EditorTaskManagerWidget() override;

	Ui::TaskManager	ui;
};

using EditorTask_ptr = std::shared_ptr<EditorTask>;

class EditorTaskManager
{
public:
	EditorTaskManager(FlexKit::ThreadManager&);
	~EditorTaskManager();

	static EditorTaskManager*	GetInstance();
	static void					PostTask	(EditorTask_ptr& task);
	static void					LaunchTask	(EditorTask_ptr& task);
private:
	static inline std::mutex			m{};
	static inline EditorTaskManager*	gInstance = nullptr;
    
    std::deque<EditorTask_ptr>	tasks{};
	FlexKit::ThreadManager&		threads;
};


std::shared_ptr<EditorTask> PostTask(std::function<void(FlexKit::iAllocator&, EditorTask_ptr)>&& fn, boost::optional<FlexKit::WorkBarrier&> barrier = {}, EditorTask_ptr parentTask = nullptr);


/**********************************************************************

Copyright (c) 2019-2026 Robert May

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
