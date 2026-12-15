#include <gtest/gtest.h>

import std;
import feather.test_types;

#include "../support/test_support.h"

using namespace feather;

namespace {

FileSystem& fs() {
	return *FileSystem::get();
}

ByteArray make_bytes(std::initializer_list<int> values) {
	ByteArray bytes;
	for (int v : values)
		bytes.push_back(static_cast<Byte>(v));
	return bytes;
}

} // namespace

TEST(Core_FileSystem, PlainPathsPassThrough) {
	const Path p = Path("some") / "relative" / "file.txt";
	EXPECT_EQ(fs().localize_path(p), p);
	EXPECT_EQ(fs().localize_path("/abs/file"), Path("/abs/file"));
}

TEST(Core_FileSystem, LocalizeResUsesProjectPath) {
	ProjectScope project;
	EXPECT_EQ(fs().localize_path("res://a/b.txt"), project.get_path() / "a/b.txt");
	EXPECT_EQ(fs().localize_path("res://"), project.get_path() / "");
	// Extra separators after the scheme collapse to one.
	EXPECT_EQ(fs().localize_path("res:///a.txt"), project.get_path() / "a.txt");
}

TEST(Core_FileSystem, LocalizeEngineUsesBasePath) {
	const Path localized = fs().localize_path("engine://data.bin");
	EXPECT_EQ(localized.filename(), "data.bin");
	EXPECT_TRUE(localized.is_absolute());
	EXPECT_FALSE(localized.string().starts_with("engine:"));
}

TEST(Core_FileSystem, LocalizeUserUsesUserDirectory) {
	UserDirScope user;
	EXPECT_EQ(fs().localize_path("user://save.dat"), user.get_path() / "save.dat");
	EXPECT_TRUE(fs().is_directory("user://"));
}

TEST(Core_FileSystem, GlobalizeRoundTrips) {
	ProjectScope project;
	UserDirScope user;

	ASSERT_TRUE(fs().write_text("res://a.txt", "x"));
	EXPECT_EQ(fs().globalize_path(fs().localize_path("res://a.txt")), Path("res://a.txt"));
	EXPECT_EQ(fs().globalize_path("res://a.txt"), Path("res://a.txt"));

	ASSERT_TRUE(fs().write_text("user://b.txt", "x"));
	EXPECT_EQ(fs().globalize_path(fs().localize_path("user://b.txt")), Path("user://b.txt"));

	ASSERT_TRUE(fs().create_directories("res://dir/sub"));
	EXPECT_EQ(fs().globalize_path(project / "dir" / "sub"), Path("res://dir/sub"));
	EXPECT_EQ(fs().globalize_path(project.get_path()), Path("res://"));
}

TEST(Core_FileSystem, GlobalizeNormalizesEverySpelling) {
	ProjectScope project;
	ASSERT_TRUE(fs().create_directories("res://d"));
	ASSERT_TRUE(fs().write_text("res://d/f.txt", "x"));
	const Path expected("res://d/f.txt");
	EXPECT_EQ(fs().globalize_path("res://d/f.txt"), expected);
	EXPECT_EQ(fs().globalize_path("res://d/../d/./f.txt"), expected);
	EXPECT_EQ(fs().globalize_path(project / "d" / ".." / "d" / "f.txt"), expected);
}

TEST(Core_FileSystem, GlobalizeOfAnOutsidePathIsTheResolvedPath) {
	ProjectScope project;
	TempDir other;
	ASSERT_TRUE(fs().write_text(other / "f.txt", "x"));
	EXPECT_EQ(fs().globalize_path(other / "f.txt"), other / "f.txt");
}

TEST(Core_FileSystem, GlobalizeOfMissingPathStillResolves) {
	ProjectScope project;
	EXPECT_EQ(fs().globalize_path("res://not/there.txt"), Path("res://not/there.txt"));
}

TEST(Core_FileSystem, ProjectInsideEngineDirectoryPrefersTheProject) {
	// The engine root is the executable's directory; a project below it must still globalize as res://.
	const Path engine_root = fs().localize_path("engine://");
	TempDir inside_dir; // not under engine; use a real nested project instead
	const Path nested =
			engine_root / std::format("feather_nested_{}", std::chrono::steady_clock::now().time_since_epoch().count());
	std::filesystem::create_directories(nested);
	std::ofstream(nested / "nested.fproj") << "{}\n";
	const Path previous = ProjectSettings::get()->get_project_path();
	ASSERT_TRUE(ProjectSettings::get()->init(nested));

	ASSERT_TRUE(fs().write_text("res://inside.txt", "x"));
	EXPECT_EQ(fs().globalize_path(nested / "inside.txt"), Path("res://inside.txt"));
	EXPECT_EQ(fs().globalize_path(engine_root / "other.bin"), Path("engine://other.bin"));

	ProjectSettings::get()->init(previous);
	std::filesystem::remove_all(nested);
}

TEST(Core_FileSystem, IsWithinProject) {
	ProjectScope project;
	TempDir outside;
	ASSERT_TRUE(fs().create_directories("res://sub"));
	ASSERT_TRUE(fs().write_text("res://sub/f.txt", "x"));
	ASSERT_TRUE(fs().write_text(outside / "o.txt", "x"));

	EXPECT_TRUE(fs().is_within_project("res://sub/f.txt"));
	EXPECT_TRUE(fs().is_within_project("res://not_yet_created.txt"));
	EXPECT_TRUE(fs().is_within_project(project / "sub" / "f.txt"));
	EXPECT_FALSE(fs().is_within_project(outside / "o.txt"));
	EXPECT_FALSE(fs().is_within_project("res://../escape.txt"));
	EXPECT_FALSE(fs().is_within_project("res://sub/../../escape.txt"));
	EXPECT_TRUE(fs().is_within_project("res://sub/../f2.txt"));
}

TEST(Core_FileSystem, IsWithinProjectFollowsSymlinks) {
	ProjectScope project;
	TempDir outside;
	ASSERT_TRUE(fs().write_text(outside / "secret.txt", "x"));
	std::error_code ec;
	std::filesystem::create_directory_symlink(outside.get_path(), project / "link", ec);
	if (ec)
		GTEST_SKIP() << "symlinks unavailable: " << ec.message();

	EXPECT_FALSE(fs().is_within_project("res://link/secret.txt"));
	EXPECT_FALSE(fs().is_within_project("res://link"));

	TempDir inside_target;
	ASSERT_TRUE(fs().create_directories("res://real"));
	std::filesystem::create_directory_symlink(project / "real", project / "alias", ec);
	ASSERT_FALSE(ec);
	EXPECT_TRUE(fs().is_within_project("res://alias"));
	EXPECT_EQ(fs().globalize_path("res://alias"), Path("res://real"));
}

TEST(Core_FileSystem, ReadAndWriteBytes) {
	TempDir dir;
	const ByteArray data = make_bytes({ 0, 1, 2, 255, 0, 7 });
	ASSERT_TRUE(fs().write_byte_array(dir / "b.bin", data));
	const auto read = fs().read_bytes(dir / "b.bin");
	ASSERT_TRUE(read.has_value());
	EXPECT_EQ(*read, data);
	EXPECT_EQ(fs().file_size(dir / "b.bin"), 6u);

	const std::array<Byte, 2> raw { static_cast<Byte>(9), static_cast<Byte>(8) };
	ASSERT_TRUE(fs().write_bytes(dir / "b.bin", raw));
	EXPECT_EQ(fs().file_size(dir / "b.bin"), 2u);
}

TEST(Core_FileSystem, ReadAndWriteText) {
	TempDir dir;
	ASSERT_TRUE(fs().write_text(dir / "t.txt", "line1\nline2\n"));
	EXPECT_EQ(fs().read_text(dir / "t.txt"), "line1\nline2\n");
	ASSERT_TRUE(fs().write_text(dir / "t.txt", "x"));
	EXPECT_EQ(fs().read_text(dir / "t.txt"), "x");
}

TEST(Core_FileSystem, EmptyFileReadsAsEmpty) {
	TempDir dir;
	ASSERT_TRUE(fs().write_text(dir / "e.txt", ""));
	const auto bytes = fs().read_bytes(dir / "e.txt");
	ASSERT_TRUE(bytes.has_value());
	EXPECT_TRUE(bytes->empty());
	EXPECT_EQ(fs().read_text(dir / "e.txt"), "");
	EXPECT_EQ(fs().file_size(dir / "e.txt"), 0u);
}

TEST(Core_FileSystem, ReadFailuresAreNullopt) {
	TempDir dir;
	EXPECT_FALSE(fs().read_bytes(dir / "missing").has_value());
	EXPECT_FALSE(fs().read_text(dir / "missing").has_value());
	ASSERT_TRUE(fs().create_directories(dir / "d"));
	EXPECT_FALSE(fs().read_bytes(dir / "d").has_value());
	EXPECT_FALSE(fs().file_size(dir / "missing").has_value());
	EXPECT_FALSE(fs().last_write_time(dir / "missing").has_value());
}

TEST(Core_FileSystem, WriteIntoMissingDirectoryFails) {
	TempDir dir;
	EXPECT_FALSE(fs().write_text(dir / "nope" / "f.txt", "x"));
}

TEST(Core_FileSystem, ExistsAndTypePredicates) {
	TempDir dir;
	ASSERT_TRUE(fs().write_text(dir / "f.txt", "x"));
	ASSERT_TRUE(fs().create_directories(dir / "d"));

	EXPECT_TRUE(fs().exists(dir / "f.txt"));
	EXPECT_TRUE(fs().is_file(dir / "f.txt"));
	EXPECT_FALSE(fs().is_directory(dir / "f.txt"));
	EXPECT_TRUE(fs().exists(dir / "d"));
	EXPECT_TRUE(fs().is_directory(dir / "d"));
	EXPECT_FALSE(fs().is_file(dir / "d"));
	EXPECT_FALSE(fs().exists(dir / "missing"));
	EXPECT_FALSE(fs().is_file(dir / "missing"));
	EXPECT_FALSE(fs().is_directory(dir / "missing"));
}

TEST(Core_FileSystem, LastWriteTimeIsRecentEpochSeconds) {
	TempDir dir;
	ASSERT_TRUE(fs().write_text(dir / "f.txt", "x"));
	const auto now =
			std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch())
					.count();
	const auto written = fs().last_write_time(dir / "f.txt");
	ASSERT_TRUE(written.has_value());
	EXPECT_LE(std::abs(now - *written), 5);
}

TEST(Core_FileSystem, CreateDirectoriesIsRecursiveAndIdempotent) {
	TempDir dir;
	EXPECT_TRUE(fs().create_directories(dir / "a" / "b" / "c"));
	EXPECT_TRUE(fs().is_directory(dir / "a" / "b" / "c"));
	EXPECT_TRUE(fs().create_directories(dir / "a" / "b" / "c"));
	ASSERT_TRUE(fs().write_text(dir / "file", "x"));
	EXPECT_FALSE(fs().create_directories(dir / "file" / "sub"));
}

TEST(Core_FileSystem, CopyOverwriteFlag) {
	TempDir dir;
	ASSERT_TRUE(fs().write_text(dir / "src.txt", "new"));
	ASSERT_TRUE(fs().write_text(dir / "dst.txt", "old"));

	// skip_existing leaves the target alone and still succeeds.
	EXPECT_TRUE(fs().copy(dir / "src.txt", dir / "dst.txt", false));
	EXPECT_EQ(fs().read_text(dir / "dst.txt"), "old");

	EXPECT_TRUE(fs().copy(dir / "src.txt", dir / "dst.txt", true));
	EXPECT_EQ(fs().read_text(dir / "dst.txt"), "new");
	EXPECT_EQ(fs().read_text(dir / "src.txt"), "new");

	EXPECT_TRUE(fs().copy(dir / "src.txt", dir / "fresh.txt"));
	EXPECT_EQ(fs().read_text(dir / "fresh.txt"), "new");
}

TEST(Core_FileSystem, CopyMissingSourceFails) {
	TempDir dir;
	EXPECT_FALSE(fs().copy(dir / "missing", dir / "dst"));
	EXPECT_FALSE(fs().exists(dir / "dst"));
}

TEST(Core_FileSystem, CopyDirectoriesRecursively) {
	TempDir dir;
	ASSERT_TRUE(fs().create_directories(dir / "src" / "inner"));
	ASSERT_TRUE(fs().write_text(dir / "src" / "a.txt", "a"));
	ASSERT_TRUE(fs().write_text(dir / "src" / "inner" / "b.txt", "b"));
	ASSERT_TRUE(fs().copy(dir / "src", dir / "dst"));
	EXPECT_EQ(fs().read_text(dir / "dst" / "a.txt"), "a");
	EXPECT_EQ(fs().read_text(dir / "dst" / "inner" / "b.txt"), "b");
}

TEST(Core_FileSystem, Rename) {
	TempDir dir;
	ASSERT_TRUE(fs().write_text(dir / "a.txt", "x"));
	EXPECT_TRUE(fs().rename(dir / "a.txt", dir / "b.txt"));
	EXPECT_FALSE(fs().exists(dir / "a.txt"));
	EXPECT_EQ(fs().read_text(dir / "b.txt"), "x");
	EXPECT_FALSE(fs().rename(dir / "missing", dir / "c.txt"));
}

TEST(Core_FileSystem, RemoveReportsNothingLeft) {
	TempDir dir;
	ASSERT_TRUE(fs().write_text(dir / "f.txt", "x"));
	EXPECT_TRUE(fs().remove(dir / "f.txt"));
	EXPECT_FALSE(fs().exists(dir / "f.txt"));
	EXPECT_TRUE(fs().remove(dir / "f.txt"));
	EXPECT_TRUE(fs().remove(dir / "never_there"));
}

TEST(Core_FileSystem, RemoveRefusesNonEmptyDirectory) {
	TempDir dir;
	ASSERT_TRUE(fs().create_directories(dir / "d"));
	ASSERT_TRUE(fs().write_text(dir / "d" / "f.txt", "x"));
	EXPECT_FALSE(fs().remove(dir / "d"));
	EXPECT_TRUE(fs().exists(dir / "d" / "f.txt"));
}

TEST(Core_FileSystem, RemoveAll) {
	TempDir dir;
	ASSERT_TRUE(fs().create_directories(dir / "d" / "e"));
	ASSERT_TRUE(fs().write_text(dir / "d" / "e" / "f.txt", "x"));
	EXPECT_TRUE(fs().remove_all(dir / "d"));
	EXPECT_FALSE(fs().exists(dir / "d"));
	EXPECT_TRUE(fs().remove_all(dir / "d"));
	EXPECT_TRUE(fs().remove_all(dir / "never_there"));
}

TEST(Core_FileSystem, ListDirectory) {
	TempDir dir;
	ASSERT_TRUE(fs().create_directories(dir / "sub" / "deep"));
	ASSERT_TRUE(fs().write_text(dir / "a.txt", "a"));
	ASSERT_TRUE(fs().write_text(dir / "sub" / "b.txt", "b"));
	ASSERT_TRUE(fs().write_text(dir / "sub" / "deep" / "c.txt", "c"));

	auto sorted = [](std::vector<Path> paths) {
		std::ranges::sort(paths);
		return paths;
	};

	EXPECT_EQ(sorted(fs().list_directory(dir.get_path())), (std::vector<Path> { dir / "a.txt", dir / "sub" }));
	EXPECT_EQ(
			sorted(fs().list_directory(dir.get_path(), true)),
			(std::vector<Path> { dir / "a.txt",
								 dir / "sub",
								 dir / "sub" / "b.txt",
								 dir / "sub" / "deep",
								 dir / "sub" / "deep" / "c.txt" })
	);
	EXPECT_TRUE(fs().list_directory(dir / "missing").empty());
	EXPECT_TRUE(fs().list_directory(dir / "missing", true).empty());
	EXPECT_TRUE(fs().list_directory(dir / "a.txt").empty());
}

TEST(Core_FileSystem, ListDirectoryAcceptsSchemePaths) {
	ProjectScope project;
	ASSERT_TRUE(fs().write_text("res://x.txt", "x"));
	const auto entries = fs().list_directory("res://");
	EXPECT_TRUE(std::ranges::contains(entries, project / "x.txt"));
}

TEST(Core_FileSystem, StaticPathHelpers) {
	EXPECT_FALSE(FileSystem::get_home().empty());
	EXPECT_EQ(FileSystem::get_current_path(), std::filesystem::current_path());
	UserDirScope user;
	EXPECT_FALSE(user.get_path().empty());
	EXPECT_TRUE(std::filesystem::is_directory(user.get_path()));
	EXPECT_NE(FileSystem::get_editor_data_path(), user.get_path());
}

TEST(Core_FileSystem, UserDataPathFollowsSettings) {
	UserDirScope first;
	const Path first_path = fs().get_user_data_path();
	EXPECT_EQ(first_path, first.get_path());

	EngineSettings::get()->set_setting(
			"application/name", Variant(std::string("other_name")), SettingSource::CommandLine
	);
	const Path second = fs().get_user_data_path();
	EXPECT_NE(second, first_path);
	EXPECT_EQ(second.parent_path().parent_path(), first_path.parent_path().parent_path());
	std::filesystem::remove_all(second);
}

TEST(Core_FileSystem, InvalidFolderNameFallsBack) {
	UserDirScope user;
	auto& settings = *EngineSettings::get();
	settings.set_setting("application/name", Variant(std::string("bad/name")), SettingSource::CommandLine);
	const Path fallback = fs().get_user_data_path();
	EXPECT_EQ(fallback.parent_path().filename(), "untitled");
	std::filesystem::remove_all(fallback);
}

TEST(Core_FileSystem, UserPathCacheIsStable) {
	UserDirScope user;
	EXPECT_EQ(fs().get_user_data_path(), fs().get_user_data_path());
}

TEST(Core_FileSystem, ReflectedMethodsAreBound) {
	const ClassInfo* info = ClassDB::get_class_info("FileSystem"_ss);
	ASSERT_NE(info, nullptr);
	EXPECT_TRUE(info->is_singleton);
}
