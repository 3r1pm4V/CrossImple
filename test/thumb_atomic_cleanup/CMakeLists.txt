add_executable(ThumbAtomicCleanupTest
  ThumbAtomicCleanupTest.cpp
)

target_include_directories(ThumbAtomicCleanupTest PRIVATE
  ${REPO_ROOT}/lib/Epub
)

target_link_libraries(ThumbAtomicCleanupTest PRIVATE
  crosspoint_test_common
  GTest::gtest_main
)

gtest_discover_tests(ThumbAtomicCleanupTest)
