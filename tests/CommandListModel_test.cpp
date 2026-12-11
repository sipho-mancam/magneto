#include <gtest/gtest.h>
#include "CommandListModel.h"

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
