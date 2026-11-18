#include "PCH.hpp"
#include "EditorTaskManager.hpp"
#include <memory>


void EditorTask::AddNextTask(std::shared_ptr<EditorTask>& task)
{
	if (state == TaskState::Completed)
	{
		EditorTaskManager::GetInstance()->LaunchTask(task);
		return;
	}
	else
	{
	    std::scoped_lock sl{ m };
	    launchCounter++;

	    workItem->Subscribe(
	        FlexKit::TypeErasedCallable<void(), 32>{ [this, _ptr = task]() mutable
	        {
			    auto c = launchCounter--;
			    if (c == 1)
				    EditorTaskManager::GetInstance()->LaunchTask(_ptr);
	        }});
	}
}


void EditorTask::SetTask(FlexKit::iWork& IN_work)
{
	if (workItem == nullptr)
	{
		workItem = &IN_work;
		workItem->Subscribe(FlexKit::TypeErasedCallable<void (), 24>{ this, &EditorTask::OnCompletion });
	}
}


void EditorTask::SetName(std::string&& newName)
{
	std::scoped_lock sl{ m };
	name = newName;
}


void EditorTask::SetDescription(std::string&& newDescription)
{
	std::scoped_lock sl{ m };
	name = newDescription;
}


std::string EditorTask::GetName() const
{
	return name;
}


std::string EditorTask::GetDescription() const
{
	return description;
}


void EditorTask::MarkStarted()
{
	state = TaskState::Running;
}


void EditorTask::MarkDone()
{
	state = TaskState::Completed;
}


void EditorTask::OnCompletion()
{
	state = TaskState::Completed;
}

EditorTaskManagerWidget::EditorTaskManagerWidget(QWidget* parent)
	: QWidget(parent)
{
	ui.setupUi(this);
}


EditorTaskManagerWidget::~EditorTaskManagerWidget()
{}


EditorTaskManager::EditorTaskManager(FlexKit::ThreadManager& IN_threads) : 
    threads{ IN_threads }
{
	if (gInstance)
	{
		FK_LOG_ERROR("Editor: Two instances of EditorTaskManager is erroneous!");
		throw(std::runtime_error{ "Editor: Two instances of EditorTaskManager is erroneous!" });
	}

	gInstance = this;
}


EditorTaskManager* EditorTaskManager::GetInstance()
{
	return gInstance;
}


EditorTaskManager::~EditorTaskManager()
{}


void EditorTaskManager::PostTask(EditorTask_ptr& task)
{
	std::unique_lock lock{ m };
	if (auto instance = GetInstance(); instance)
	{
		instance->tasks.push_back(task);
		instance->threads.AddWork(task->workItem);
	}
	else
		FK_ASSERT("Editor: Failed to post task!");
}


void EditorTaskManager::LaunchTask(EditorTask_ptr& task)
{
	if (auto instance = GetInstance(); instance)
		instance->threads.AddWork(task->workItem);
}


std::shared_ptr<EditorTask> PostTask(std::function<void (FlexKit::iAllocator&, EditorTask_ptr thisTask)>&& fn, boost::optional<FlexKit::WorkBarrier&> barrier, EditorTask_ptr taskDependency)
{
	auto task = std::make_shared<EditorTask>();
	
	auto& workItem = FlexKit::CreateWorkItem(
        [thisFn = std::move(fn), task](FlexKit::iAllocator* allocator) mutable
        {
			task->MarkStarted();
			thisFn(*allocator, task);
			task->MarkDone();
        }, 
        FlexKit::SystemAllocator);

	task->workItem = workItem;

	if (taskDependency)
		taskDependency->AddNextTask(task);
	else
	    EditorTaskManager::GetInstance()->PostTask(task);

	if (barrier)
		barrier.value().AddWork(workItem);


	return task;
}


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
