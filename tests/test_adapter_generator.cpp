//тесты на генератор  запускают скрипт как процесс и ищут подстроки в выходных файлах. Они не проверяют, что код компилируется.


#include <gtest/gtest.h>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

namespace fs = std::filesystem;

namespace
{
    std::string readFile(const fs::path &p)
    {
        std::ifstream f(p);
        std::ostringstream ss;
        ss << f.rdbuf();
        return ss.str();
    }

    // Запускает: python generate_adapters.py <outDir> <header>
    int runGenerator(const fs::path &outDir, const std::string &headerName)
    {
        std::string cmd = "\"" + std::string(ADAPTER_GEN_PYTHON) + "\" \"" +
                          ADAPTER_GEN_SCRIPT + "\" \"" + outDir.string() + "\" \"" +
                          (fs::path(ADAPTER_GEN_HEADERS_DIR) / headerName).string() + "\" 2>&1";
#ifdef _WIN32
        cmd = "\"" + cmd + "\""; // cmd.exe снимает внешние кавычки
#endif
        return std::system(cmd.c_str());
    }

    bool contains(const std::string &text, const std::string &part)
    {
        return text.find(part) != std::string::npos;
    }
}

TEST(AdapterGenerator, MovableAdapterIsGenerated)
{
    fs::path out = fs::temp_directory_path() / "adapter_gen_movable";
    fs::remove_all(out);

    ASSERT_EQ(runGenerator(out, "Movable.h"), 0);

    std::string h = readFile(out / "MovableAdapter.h");
    EXPECT_TRUE(contains(h, "class MovableAdapter : public Movable"));
    EXPECT_TRUE(contains(h, "Vector getPosition() const override;"));
    EXPECT_TRUE(contains(h, "void setPosition(Vector newPosition) override;"));

    std::string cpp = readFile(out / "MovableAdapter.cpp");
    EXPECT_TRUE(contains(cpp, "\"Movable.position.get\""));
    EXPECT_TRUE(contains(cpp, "\"Movable.velocity.get\""));
    EXPECT_TRUE(contains(cpp, "\"Movable.position.set\""));

    fs::remove_all(out);
}

TEST(AdapterGenerator, NonGetterMethodKeepsPlainKey)
{
    fs::path out = fs::temp_directory_path() / "adapter_gen_velocity";
    fs::remove_all(out);

    ASSERT_EQ(runGenerator(out, "VelocityChangeable.h"), 0);

    std::string cpp = readFile(out / "VelocityChangeableAdapter.cpp");
    EXPECT_TRUE(contains(cpp, "\"VelocityChangeable.hasVelocity\""));
    EXPECT_FALSE(contains(cpp, "\"VelocityChangeable.hasVelocity.get\""));

    fs::remove_all(out);
}

TEST(AdapterGenerator, MissingHeaderFails)
{
    fs::path out = fs::temp_directory_path() / "adapter_gen_missing";
    EXPECT_NE(runGenerator(out, "DoesNotExist.h"), 0);
    fs::remove_all(out);
}

TEST(AdapterGenerator, VoidMethodBecomesCommandWithPlainKey)
{
    fs::path out = fs::temp_directory_path() / "adapter_gen_finishable";
    fs::remove_all(out);

    ASSERT_EQ(runGenerator(out, "Finishable.h"), 0);

    std::string cpp = readFile(out / "FinishableAdapter.cpp");
    EXPECT_TRUE(contains(cpp, "Resolve<CommandPtr>(\"Finishable.finish\""));

    fs::remove_all(out);
}