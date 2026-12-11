#include <gtest/gtest.h>
#include "CommandListModel.h"
#include <QSignalSpy>

namespace {
QString text(const magneto::CommandListModel& model, int row) {
    return model.data(model.index(row, 0), magneto::CommandListModel::TextRole).toString();
}
QString status(const magneto::CommandListModel& model, int row) {
    return model.data(model.index(row, 0), magneto::CommandListModel::StatusRole).toString();
}
}

TEST(CommandListModelTest, GroupsLateSegmentsByCommand) {
    magneto::CommandListModel model;
    const int first = model.startCommand();
    model.segmentQueued(first);
    model.segmentQueued(first);
    model.endCommand(first, false);
    const int second = model.startCommand();
    model.segmentQueued(second);
    model.endCommand(second, false);
    EXPECT_EQ(status(model, first), "Transcribing...");
    model.segmentReady(first, "Open");
    model.segmentReady(second, "Second command");
    model.segmentReady(first, "the browser");
    EXPECT_EQ(text(model, first), "Open the browser");
    EXPECT_EQ(text(model, second), "Second command");
    EXPECT_EQ(status(model, first), "Complete");
    EXPECT_EQ(status(model, second), "Complete");
}

TEST(CommandListModelTest, LatestCommandIgnoresLateOlderSegmentsAndResets) {
    magneto::CommandListModel model;
    QSignalSpy changes(&model, &magneto::CommandListModel::latestCommandChanged);
    const int first = model.startCommand();
    model.segmentQueued(first);
    model.segmentQueued(first);
    model.segmentReady(first, "Open");
    EXPECT_EQ(model.latestCommand(), "Open");
    const int second = model.startCommand();
    model.segmentQueued(second);
    EXPECT_EQ(model.latestCommand(), "Open");
    model.segmentReady(second, "Turn on [noise] lights");
    EXPECT_EQ(model.latestCommand(), "Turn on lights");
    const auto count = changes.size();
    model.segmentReady(first, "the browser");
    EXPECT_EQ(text(model, 0), "Open the browser");
    EXPECT_EQ(model.latestCommand(), "Turn on lights");
    EXPECT_EQ(changes.size(), count);
    model.endCommand(first, false);
    model.endCommand(second, false);
    const int noise = model.startCommand();
    model.segmentQueued(noise);
    model.segmentReady(noise, "[BLANK_AUDIO]");
    model.endCommand(noise, false);
    EXPECT_EQ(model.latestCommand(), "Turn on lights");
    model.clear();
    EXPECT_TRUE(model.latestCommand().isEmpty());
    EXPECT_EQ(changes.size(), count + 1);
}

TEST(CommandListModelTest, PreservesErrorsAndInterruptedCommands) {
    magneto::CommandListModel model;
    const int first = model.startCommand();
    model.segmentQueued(first);
    model.endCommand(first, true);
    EXPECT_EQ(status(model, first), "Interrupted (transcribing...)");
    model.segmentReady(first, "partial");
    EXPECT_EQ(status(model, first), "Interrupted");
    EXPECT_EQ(text(model, first), "partial");

    const int second = model.startCommand();
    model.segmentQueued(second);
    model.segmentQueued(second);
    model.segmentRejected(second, "Queue full");
    model.segmentReady(second, "earlier segment");
    EXPECT_TRUE(status(model, second).contains("Queue full"));
    EXPECT_EQ(text(model, second), "earlier segment");

    const int third = model.startCommand();
    model.segmentQueued(third);
    model.endCommand(third, false);
    model.failPending("Model failed");
    EXPECT_TRUE(status(model, third).contains("Model failed"));
    model.clear();
    EXPECT_EQ(model.rowCount(), 0);
}

TEST(CommandListModelTest, FiltersAnnotationsAcrossSegmentsAndKeepsSpokenText) {
    magneto::CommandListModel model;
    const int command = model.startCommand();
    model.segmentQueued(command);
    model.segmentQueued(command);
    model.segmentReady(command, "Open (background");
    EXPECT_EQ(text(model, 0), "Open");
    model.endCommand(command, false);
    model.segmentReady(command, "noise [footsteps]) settings [BLANK_AUDIO].");
    EXPECT_EQ(model.rowCount(), 1);
    EXPECT_EQ(text(model, 0), "Open settings.");
    EXPECT_EQ(status(model, 0), "Complete");

    const int second = model.startCommand();
    model.segmentQueued(second);
    model.segmentReady(second, "Turn(music)off");
    model.endCommand(second, false);
    EXPECT_EQ(text(model, 1), "Turn off");

    const int third = model.startCommand();
    model.segmentQueued(third);
    model.segmentReady(third, "Keep (unfinished");
    model.endCommand(third, false);
    EXPECT_EQ(text(model, 2), "Keep (unfinished");
}

TEST(CommandListModelTest, RemovesNoiseOnlyWithoutBreakingPendingCommandIds) {
    magneto::CommandListModel model;
    const int noise = model.startCommand();
    model.segmentQueued(noise);
    model.endCommand(noise, false);
    const int speech = model.startCommand();
    model.segmentQueued(speech);
    model.endCommand(speech, false);
    model.segmentReady(noise, "[BLANK_AUDIO] (foot prints).");
    ASSERT_EQ(model.rowCount(), 1);
    EXPECT_EQ(status(model, 0), "Transcribing...");
    model.segmentReady(speech, "Open the browser");
    EXPECT_EQ(text(model, 0), "Open the browser");

    const int later = model.startCommand();
    model.segmentQueued(later);
    model.segmentReady(later, "(wind)");
    model.segmentQueued(later);
    model.segmentRejected(later, "Model failed");
    model.endCommand(later, false);
    ASSERT_EQ(model.rowCount(), 2);
    EXPECT_TRUE(status(model, 1).contains("Model failed"));
}

TEST(CommandListModelTest, FailsPendingCommandsAfterEarlierNoiseWasRemoved) {
    magneto::CommandListModel model;
    const int noise = model.startCommand();
    model.segmentQueued(noise);
    model.segmentReady(noise, "(noise)");
    model.endCommand(noise, false);
    const int pending = model.startCommand();
    model.segmentQueued(pending);
    model.endCommand(pending, false);
    model.failPending("Model failed");
    ASSERT_EQ(model.rowCount(), 1);
    EXPECT_TRUE(status(model, 0).contains("Model failed"));
}
