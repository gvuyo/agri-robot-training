#include "sequence_tracker.hpp"

#include <gtest/gtest.h>

using namespace agri::protocol;

TEST(SequenceTracker, AcceptsFirstSequence) {
    SequenceTracker tracker;

    ASSERT_TRUE(tracker.begin_run("tractor01", "run01"));

    EXPECT_EQ(
        tracker.accept("tractor01", "run01", 0),
        SequenceResult::ACCEPTED
    );
}

TEST(SequenceTracker, RejectsDuplicateSequence) {
    SequenceTracker tracker;

    ASSERT_TRUE(tracker.begin_run("tractor01", "run01"));

    EXPECT_EQ(
        tracker.accept("tractor01", "run01", 10),
        SequenceResult::ACCEPTED
    );

    EXPECT_EQ(
        tracker.accept("tractor01", "run01", 10),
        SequenceResult::DUPLICATE
    );
}

TEST(SequenceTracker, DetectsNonConsecutiveDuplicate) {
    SequenceTracker tracker;

    ASSERT_TRUE(tracker.begin_run("tractor01", "run01"));

    EXPECT_EQ(
        tracker.accept("tractor01", "run01", 10),
        SequenceResult::ACCEPTED
    );

    EXPECT_EQ(
        tracker.accept("tractor01", "run01", 11),
        SequenceResult::ACCEPTED
    );

    EXPECT_EQ(
        tracker.accept("tractor01", "run01", 10),
        SequenceResult::DUPLICATE
    );
}

TEST(SequenceTracker, SeparatesDifferentSenders) {
    SequenceTracker tracker;

    ASSERT_TRUE(tracker.begin_run("tractor01", "run01"));
    ASSERT_TRUE(tracker.begin_run("tractor02", "run01"));

    EXPECT_EQ(
        tracker.accept("tractor01", "run01", 0),
        SequenceResult::ACCEPTED
    );

    EXPECT_EQ(
        tracker.accept("tractor02", "run01", 0),
        SequenceResult::ACCEPTED
    );
}

TEST(SequenceTracker, SeparatesDifferentRuns) {
    SequenceTracker tracker;

    ASSERT_TRUE(tracker.begin_run("tractor01", "run01"));
    ASSERT_TRUE(tracker.begin_run("tractor01", "run02"));

    EXPECT_EQ(
        tracker.accept("tractor01", "run01", 0),
        SequenceResult::ACCEPTED
    );

    EXPECT_EQ(
        tracker.accept("tractor01", "run02", 0),
        SequenceResult::ACCEPTED
    );
}

TEST(SequenceTracker, RejectsUnknownRun) {
    SequenceTracker tracker;

    EXPECT_EQ(
        tracker.accept("tractor01", "run01", 0),
        SequenceResult::UNKNOWN_RUN
    );
}

TEST(SequenceTracker, AllowsSequenceAgainInNewRun) {
    SequenceTracker tracker;

    ASSERT_TRUE(tracker.begin_run("tractor01", "run01"));

    EXPECT_EQ(
        tracker.accept("tractor01", "run01", 0),
        SequenceResult::ACCEPTED
    );

    ASSERT_TRUE(tracker.end_run("tractor01", "run01"));
    ASSERT_TRUE(tracker.begin_run("tractor01", "run02"));

    EXPECT_EQ(
        tracker.accept("tractor01", "run02", 0),
        SequenceResult::ACCEPTED
    );
}

TEST(SequenceTracker, RejectsDuplicateRunRegistration) {
    SequenceTracker tracker;

    EXPECT_TRUE(tracker.begin_run("tractor01", "run01"));

    EXPECT_FALSE(tracker.begin_run("tractor01", "run01"));
}

TEST(SequenceTracker, RejectsEmptySenderOrRun) {
    SequenceTracker tracker;

    EXPECT_FALSE(tracker.begin_run("", "run01"));
    EXPECT_FALSE(tracker.begin_run("tractor01", ""));
}

TEST(SequenceTracker, AcceptsMaximumUint32Sequence) {
    SequenceTracker tracker;

    ASSERT_TRUE(tracker.begin_run("tractor01", "run01"));

    EXPECT_EQ(
        tracker.accept(
            "tractor01",
            "run01",
            UINT32_MAX
        ),
        SequenceResult::ACCEPTED
    );
}
