#include <EditorTextureResources.hpp>
#include <filesystem>

namespace FlexKit
{
	bool BlobExists(const std::string& objectID)
	{
		return std::filesystem::exists(FlexKit::GetProjectResourceDir() + "/" + objectID);
	}
}
