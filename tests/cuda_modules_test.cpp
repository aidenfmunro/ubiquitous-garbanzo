#include "pwbench/modules/argon2id.cuh"
#include "pwbench/modules/argon2id.hpp"
#include "pwbench/modules/md5.cuh"
#include "pwbench/modules/sha256.cuh"
#include "pwbench/modules/wordlist.hpp"

#include "cuda_fixtures.hpp"
#include "cuda_test_support.hpp"
#include "module_fixtures.hpp"
#include "temp_directory.hpp"

#include <future>

namespace {

using CudaModulesTest = fixtures::CudaTest;

pwbench::Registry registry() {
    pwbench::Registry registry;
    pwbench::register_cuda<fixtures::CudaSumModule, fixtures::BlocksModule>(registry);
    pwbench::register_cuda<fixtures::CudaSumModule, fixtures::CounterModule>(registry);
    pwbench::register_cuda<pwbench::Md5CudaModule, fixtures::BlocksModule>(registry);
    pwbench::register_cuda<pwbench::Md5CudaModule, pwbench::WordlistModule>(registry);
    pwbench::register_cuda<pwbench::Sha256CudaModule, fixtures::BlocksModule>(registry);
    pwbench::register_cuda<pwbench::Sha256CudaModule, pwbench::WordlistModule>(registry);
    pwbench::register_cpu<pwbench::Argon2idModule, fixtures::BlocksModule>(registry);
    pwbench::register_cuda<pwbench::Argon2idCudaModule, fixtures::BlocksModule>(registry);
    pwbench::register_cuda<pwbench::Argon2idCudaModule, pwbench::WordlistModule>(registry);
    return registry;
}

TEST(CudaOptionsTest, RejectsInvalidParametersBeforeTargetPreparation) {
    auto registry = ::registry();
    const pwbench::Selection selection{"test-cuda-sum", "test-blocks", pwbench::Backend::cuda};
    for (const auto& [name, value] :
         std::vector<std::pair<std::string, std::string>>{{"device", "-1"},
                                                          {"device", "2147483648"},
                                                          {"device", "bad"},
                                                          {"device", ""},
                                                          {"device", "1x"},
                                                          {"batch-size", "0"},
                                                          {"batch-size", "-1"},
                                                          {"batch-bytes", "0"},
                                                          {"batch-bytes", "18446744073709551616"},
                                                          {"threads", "1"}}) {
        const auto before = fixtures::CudaSumModule::preparations;
        EXPECT_THROW(registry.prepare(selection, {{nullptr, 0}, {{name, value}}}),
                     std::invalid_argument);
        EXPECT_EQ(fixtures::CudaSumModule::preparations, before);
    }
}

TEST(CudaOptionsTest, PreparesWithoutInitializingCudaAndHasIndependentSchemas) {
    auto registry = ::registry();
    const pwbench::Selection selection{"test-cuda-sum", "test-blocks", pwbench::Backend::cuda};
    auto experiment = registry.prepare(selection, {{nullptr, 0}, {{"device", "0"}}});
    EXPECT_EQ(experiment.target_hash, "0");
    const auto result = experiment.run({.max_checks = 0, .time_limit = std::nullopt});
    EXPECT_EQ(result.reason, pwbench::StopReason::check_limit);
    EXPECT_EQ(result.checks, 0U);
    EXPECT_TRUE(registry.supports({"md5", "wordlist", pwbench::Backend::cuda}));
    EXPECT_TRUE(registry.supports({"sha256", "wordlist", pwbench::Backend::cuda}));
    EXPECT_TRUE(registry.supports({"argon2id", "wordlist", pwbench::Backend::cuda}));
    EXPECT_THROW(
        (pwbench::register_cuda<fixtures::CudaSumModule, fixtures::BlocksModule>(registry)),
        std::invalid_argument);
}

TEST(CudaOptionsTest, Argon2idWorkspaceIsCudaOnlyAndValidatedWithoutDevice) {
    auto registry = ::registry();
    const pwbench::Selection selection{"argon2id", "test-blocks", pwbench::Backend::cuda};
    const auto schema = registry.options(selection);
    const auto workspace = std::ranges::find(schema, "workspace-mib", &pwbench::OptionSpec::name);
    ASSERT_NE(workspace, schema.end());
    EXPECT_EQ(workspace->default_value, "1024");
    const auto memory = std::ranges::find(schema, "memory-kib", &pwbench::OptionSpec::name);
    ASSERT_NE(memory, schema.end());
    EXPECT_EQ(memory->default_value, "65536");
    for (const auto* value : {"0", "-1", "", "bad", "18446744073709551615"}) {
        EXPECT_THROW(registry.prepare(selection, {{}, {{"workspace-mib", value}}}),
                     std::invalid_argument);
    }
    EXPECT_THROW(registry.prepare({"argon2id", "test-blocks", pwbench::Backend::cpu},
                                  {{}, {{"workspace-mib", "1"}}}),
                 std::invalid_argument);
    EXPECT_THROW(registry.prepare({"md5", "test-blocks", pwbench::Backend::cuda},
                                  {{}, {{"workspace-mib", "1"}}}),
                 std::invalid_argument);
    auto prepared = registry.prepare(selection, {{}, {{"memory-kib", "8"}, {"iterations", "1"}}});
    const auto result = prepared.run({.max_checks = 0, .time_limit = std::nullopt});
    EXPECT_EQ(result.reason, pwbench::StopReason::check_limit);
    EXPECT_EQ(result.checks, 0U);
}

TEST_F(CudaModulesTest, Argon2idOwnsStateForRepeatedAndConcurrentRuns) {
    pwbench::PreparedExperiment prepared;
    {
        auto registry = ::registry();
        const auto password = fixtures::bytes("beta");
        pwbench::Parameters parameters{{"memory-kib", "32"},
                                       {"iterations", "2"},
                                       {"lanes", "2"},
                                       {"workspace-mib", "1"},
                                       {"batch-size", "2"}};
        prepared = registry.prepare({"argon2id", "test-blocks", pwbench::Backend::cuda},
                                    {fixtures::view(password), parameters});
        parameters.erase("workspace-mib");
        parameters.erase("batch-size");
        const auto cpu = registry.prepare({"argon2id", "test-blocks", pwbench::Backend::cpu},
                                          {fixtures::view(password), parameters});
        EXPECT_EQ(prepared.target_hash, cpu.target_hash);
    }
    for (int i = 0; i < 2; ++i) {
        const auto result = prepared.run();
        EXPECT_EQ(result.reason, pwbench::StopReason::found) << result.error;
        EXPECT_EQ(result.candidate, fixtures::bytes("beta"));
        EXPECT_EQ(result.checks, 2U);
    }
    auto first = std::async(std::launch::async, [&prepared] { return prepared.run(); });
    auto second = std::async(std::launch::async, [&prepared] { return prepared.run(); });
    for (auto* future : {&first, &second}) {
        const auto result = future->get();
        EXPECT_EQ(result.reason, pwbench::StopReason::found) << result.error;
        EXPECT_EQ(result.candidate, fixtures::bytes("beta"));
        EXPECT_EQ(result.checks, 2U);
    }
}

TEST_F(CudaModulesTest, OwnsMoveOnlyTargetAndConfigurationAcrossRepeatedRuns) {
    const auto before = fixtures::CudaSumModule::preparations;
    pwbench::PreparedExperiment prepared;
    {
        auto registry = ::registry();
        auto password = fixtures::bytes("beta");
        prepared = registry.prepare({"test-cuda-sum", "test-blocks", pwbench::Backend::cuda},
                                    {fixtures::view(password), {}});
    }
    const auto copy = prepared;
    const pwbench::PreparedExperiment* experiments[]{&prepared, &copy};
    for (const auto* experiment : experiments) {
        const auto result = experiment->run();
        EXPECT_EQ(result.reason, pwbench::StopReason::found) << result.error;
        EXPECT_EQ(result.candidate, fixtures::bytes("beta"));
        EXPECT_EQ(result.checks, 2U);
    }
    EXPECT_EQ(fixtures::CudaSumModule::preparations, before + 1);
}

TEST_F(CudaModulesTest, IndependentlyCombinesAlgorithmsAndStrategies) {
    auto registry = ::registry();
    const pwbench::Candidate password{4};
    const auto counter = registry.prepare({"test-cuda-sum", "test-counter", pwbench::Backend::cuda},
                                          {fixtures::view(password), {}});
    EXPECT_EQ(counter.run().candidate, password);
    const auto text = fixtures::bytes("beta");
    const auto md5 = registry.prepare({"md5", "test-blocks", pwbench::Backend::cuda},
                                      {fixtures::view(text), {}});
    EXPECT_EQ(md5.target_hash, "987bcab01b929eb2c07877b224215c92");
    EXPECT_EQ(md5.run().candidate, text);
    const auto sha256 = registry.prepare({"sha256", "test-blocks", pwbench::Backend::cuda},
                                         {fixtures::view(text), {}});
    EXPECT_EQ(sha256.target_hash,
              "f44e64e75f3948e9f73f8dfa94721c4ce8cbb4f265c4790c702b2d41cfbf2753");
    EXPECT_EQ(sha256.run().candidate, text);
}

TEST_F(CudaModulesTest, UsesIndependentSessionsForConcurrentRuns) {
    auto registry = ::registry();
    const auto password = fixtures::bytes("beta");
    auto prepared = registry.prepare({"md5", "test-blocks", pwbench::Backend::cuda},
                                     {fixtures::view(password), {}});
    auto first = std::async(std::launch::async, [&prepared] { return prepared.run(); });
    auto second = std::async(std::launch::async, [&prepared] { return prepared.run(); });
    for (auto* future : {&first, &second}) {
        const auto result = future->get();
        EXPECT_EQ(result.reason, pwbench::StopReason::found) << result.error;
        EXPECT_EQ(result.candidate, password);
    }
}

TEST_F(CudaModulesTest, UsesWordlistAndReportsCreationErrors) {
    TempDirectory directory;
    auto registry = ::registry();
    const auto password = fixtures::bytes("beta");
    auto prepared =
        registry.prepare({"md5", "wordlist", pwbench::Backend::cuda},
                         {fixtures::view(password),
                          {{"wordlist", directory.write("words.txt", "alpha\nbeta\n").string()}}});
    EXPECT_EQ(prepared.run().candidate, password);
    auto missing = registry.prepare(
        {"md5", "wordlist", pwbench::Backend::cuda},
        {fixtures::view(password), {{"wordlist", (directory.path() / "missing.txt").string()}}});
    const auto error = missing.run();
    EXPECT_EQ(error.reason, pwbench::StopReason::error);
    EXPECT_NE(error.error.find("cannot open wordlist"), std::string::npos);
}

}
