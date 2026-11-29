#include "../FEFileSystem.h"
#include "../FEPlatform.h"
#include "gtest/gtest.h"

#include <chrono>
#include <filesystem>
#include <fstream>

#if FE_PLATFORM(WINDOWS)
	#include <windows.h>
#endif

using namespace FocalEngine;

// Each test has its own empty folder in the working folder.
class FEFileSystemTest : public testing::Test
{
protected:
	std::string Folder;

	void SetUp() override
	{
		Folder = FILE_SYSTEM.GetCurrentWorkingPath() + "/FEFileSystemTest_" + testing::UnitTest::GetInstance()->current_test_info()->name();
		std::filesystem::remove_all(Folder);
		std::filesystem::create_directories(Folder);
	}

	void TearDown() override
	{
		std::error_code ErrorCode;
		std::filesystem::remove_all(Folder, ErrorCode);
	}

	std::string CreateFileWithText(const std::string& Name, const std::string& Text) const
	{
		const std::string Path = Folder + "/" + Name;
		std::ofstream File(Path, std::ios::binary);
		File << Text;
		return Path;
	}
};

TEST_F(FEFileSystemTest, DoesFileExist_FileFolderAndMissingPath_OnlyFileExists)
{
	const std::string FilePath = CreateFileWithText("File.txt", "12345");

	EXPECT_TRUE(FILE_SYSTEM.DoesFileExist(FilePath));
	EXPECT_FALSE(FILE_SYSTEM.DoesFileExist(Folder));
	EXPECT_FALSE(FILE_SYSTEM.DoesFileExist(Folder + "/Missing.txt"));
	EXPECT_FALSE(FILE_SYSTEM.DoesFileExist(Folder + "/MissingFolder/File.txt"));
	EXPECT_FALSE(FILE_SYSTEM.DoesFileExist(""));
}

TEST_F(FEFileSystemTest, DoesDirectoryExist_FileFolderAndMissingPath_OnlyFolderExists)
{
	const std::string FilePath = CreateFileWithText("File.txt", "12345");

	EXPECT_TRUE(FILE_SYSTEM.DoesDirectoryExist(Folder));
	EXPECT_FALSE(FILE_SYSTEM.DoesDirectoryExist(FilePath));
	EXPECT_FALSE(FILE_SYSTEM.DoesDirectoryExist(Folder + "/MissingFolder"));
	EXPECT_FALSE(FILE_SYSTEM.DoesDirectoryExist(""));
}

TEST_F(FEFileSystemTest, GetFileSize_FileFolderAndMissingPath_SizeOnlyForFile)
{
	const std::string FilePath = CreateFileWithText("File.txt", "12345");
	const std::string EmptyFilePath = CreateFileWithText("Empty.txt", "");

	EXPECT_EQ(FILE_SYSTEM.GetFileSize(FilePath), 5u);
	EXPECT_EQ(FILE_SYSTEM.GetFileSize(EmptyFilePath), 0u);
	EXPECT_EQ(FILE_SYSTEM.GetFileSize(Folder), 0u);
	EXPECT_EQ(FILE_SYSTEM.GetFileSize(Folder + "/Missing.txt"), 0u);
}

TEST_F(FEFileSystemTest, GetFileLastWriteTime_FileFolderAndMissingPath_TimeOnlyForFile)
{
	const std::string FilePath = CreateFileWithText("File.txt", "12345");
	const uint64_t CurrentTime = static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::system_clock::now().time_since_epoch()).count());
	const uint64_t Minute = 60ull * 1000000000ull;

	const uint64_t WriteTime = FILE_SYSTEM.GetFileLastWriteTime(FilePath);
	EXPECT_GT(WriteTime, CurrentTime - Minute);
	EXPECT_LT(WriteTime, CurrentTime + Minute);
	EXPECT_EQ(FILE_SYSTEM.GetFileLastWriteTime(Folder), 0u);
	EXPECT_EQ(FILE_SYSTEM.GetFileLastWriteTime(Folder + "/Missing.txt"), 0u);
}

TEST_F(FEFileSystemTest, IsFileInUse_ClosedFileFolderAndMissingPath_NotInUse)
{
	const std::string FilePath = CreateFileWithText("File.txt", "12345");

	EXPECT_FALSE(FILE_SYSTEM.IsFileInUse(FilePath));
	EXPECT_FALSE(FILE_SYSTEM.IsFileInUse(Folder));
	EXPECT_FALSE(FILE_SYSTEM.IsFileInUse(Folder + "/Missing.txt"));
	EXPECT_FALSE(FILE_SYSTEM.IsFileInUse(Folder + "/MissingFolder/File.txt"));
	EXPECT_FALSE(FILE_SYSTEM.IsFileInUse(""));

	// The check itself does not change the file or keep it open.
	EXPECT_EQ(FILE_SYSTEM.GetFileSize(FilePath), 5u);
	EXPECT_TRUE(FILE_SYSTEM.RemoveFile(FilePath));
}

#if FE_PLATFORM(WINDOWS)
TEST_F(FEFileSystemTest, IsFileInUse_FileOpenForWritingOrReading_InUseUntilClosed)
{
	const std::string FilePath = CreateFileWithText("File.txt", "12345");

	std::ofstream OutputFile(FilePath, std::ios::binary | std::ios::app);
	ASSERT_TRUE(OutputFile.is_open());
	EXPECT_TRUE(FILE_SYSTEM.IsFileInUse(FilePath));
	OutputFile.close();
	EXPECT_FALSE(FILE_SYSTEM.IsFileInUse(FilePath));

	std::ifstream InputFile(FilePath, std::ios::binary);
	ASSERT_TRUE(InputFile.is_open());
	EXPECT_TRUE(FILE_SYSTEM.IsFileInUse(FilePath));
	InputFile.close();
	EXPECT_FALSE(FILE_SYSTEM.IsFileInUse(FilePath));
}

// A file that was deleted while another handle of it is open stays in its folder until that handle is closed,
// and Windows refuses every question about it with "access denied".
TEST_F(FEFileSystemTest, FileQueries_FileDeletedWhileOpen_NoExceptionAndFileIsInUseUntilClosed)
{
	const std::string FilePath = CreateFileWithText("DeletedWhileOpen.txt", "12345");
	const DWORD ShareAll = FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE;

	const HANDLE OpenHandle = CreateFileA(FilePath.c_str(), GENERIC_READ, ShareAll, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
	ASSERT_NE(OpenHandle, INVALID_HANDLE_VALUE);

	const HANDLE DeleteHandle = CreateFileA(FilePath.c_str(), DELETE, ShareAll, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
	ASSERT_NE(DeleteHandle, INVALID_HANDLE_VALUE);
	FILE_DISPOSITION_INFO Disposition;
	Disposition.DeleteFile = TRUE;
	ASSERT_TRUE(SetFileInformationByHandle(DeleteHandle, FileDispositionInfo, &Disposition, sizeof(Disposition)));
	CloseHandle(DeleteHandle);

	// Test is valid only if the file really is in that state.
	const HANDLE RefusedHandle = CreateFileA(FilePath.c_str(), GENERIC_READ, ShareAll, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
	ASSERT_EQ(RefusedHandle, INVALID_HANDLE_VALUE);
	ASSERT_EQ(GetLastError(), static_cast<DWORD>(ERROR_ACCESS_DENIED));

	EXPECT_NO_THROW(EXPECT_FALSE(FILE_SYSTEM.DoesFileExist(FilePath)));
	EXPECT_NO_THROW(EXPECT_FALSE(FILE_SYSTEM.DoesDirectoryExist(FilePath)));
	EXPECT_NO_THROW(EXPECT_EQ(FILE_SYSTEM.GetFileSize(FilePath), 0u));
	EXPECT_NO_THROW(EXPECT_EQ(FILE_SYSTEM.GetFileLastWriteTime(FilePath), 0u));
	EXPECT_NO_THROW(EXPECT_TRUE(FILE_SYSTEM.IsFileInUse(FilePath)));

	CloseHandle(OpenHandle);
	EXPECT_FALSE(FILE_SYSTEM.DoesFileExist(FilePath));
	EXPECT_FALSE(FILE_SYSTEM.IsFileInUse(FilePath));
}

// Other program can delete a file in the moment it is being checked.
TEST_F(FEFileSystemTest, IsFileInUse_FileOpenedWithTheSameSharing_CanBeDeleted)
{
	const std::string FilePath = CreateFileWithText("File.txt", "12345");

	const HANDLE CheckHandle = CreateFileA(FilePath.c_str(), GENERIC_READ, FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
	ASSERT_NE(CheckHandle, INVALID_HANDLE_VALUE);
	EXPECT_TRUE(DeleteFileA(FilePath.c_str()));
	CloseHandle(CheckHandle);

	EXPECT_FALSE(FILE_SYSTEM.DoesFileExist(FilePath));
}
#else
TEST_F(FEFileSystemTest, IsFileInUse_FileOpenForWriting_NotInUse)
{
	const std::string FilePath = CreateFileWithText("File.txt", "12345");

	std::ofstream OutputFile(FilePath, std::ios::binary | std::ios::app);
	ASSERT_TRUE(OutputFile.is_open());
	EXPECT_FALSE(FILE_SYSTEM.IsFileInUse(FilePath));
}
#endif
