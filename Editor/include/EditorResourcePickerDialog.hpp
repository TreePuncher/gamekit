#pragma once

#include <QWidget>
#include <functional>
#include <qdialog.h>
#include <vector>

#include "ui_EditorResourcePickerDialog.h"
#include "EditorProject.hpp"
#include "EditorResourceIDs.hpp"

/************************************************************************************************/

using OnSelectionCallback = std::function<void (ProjectResource_ptr)>;
using OnSelectionCloseCallback = std::function<void ()>;

class EditorProject;

class EditorResourcePickerDialog : public QDialog
{
	Q_OBJECT

public:
	EditorResourcePickerDialog(ResourceID_t resourceType, EditorProject&, QWidget *parent = Q_NULLPTR);
	~EditorResourcePickerDialog();

	void OnSelection(OnSelectionCallback);
	void OnClose(OnSelectionCloseCallback);

private:
	std::vector<ProjectResource_ptr>	filteredResources;
	OnSelectionCallback					onAccept;
	OnSelectionCloseCallback			onClose;
	Ui::EditorResourcePickerDialog		ui;
	EditorProject&						project;
};


/************************************************************************************************/
