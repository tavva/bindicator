// ABOUTME: Tests for the Mailbox abstraction using the test fake
// ABOUTME: Covers send/receive, FIFO ordering, capacity overflow, and empty receive
#include <gtest/gtest.h>
#include "src/platform/mailbox.h"

using namespace bindicator;

TEST(MailboxTest, SendThenReceiveReturnsItem) {
    Mailbox<int> mailbox(4);
    mailbox.send(42);

    int item = 0;
    EXPECT_TRUE(mailbox.receive(item, 0));
    EXPECT_EQ(item, 42);
}

TEST(MailboxTest, ReceiveEmptyMailboxReturnsFalse) {
    Mailbox<int> mailbox(4);

    int item = 0;
    EXPECT_FALSE(mailbox.receive(item, 0));
}

TEST(MailboxTest, MultipleSendsReceivedInFifoOrder) {
    Mailbox<int> mailbox(4);
    mailbox.send(1);
    mailbox.send(2);
    mailbox.send(3);

    int item = 0;
    EXPECT_TRUE(mailbox.receive(item, 0));
    EXPECT_EQ(item, 1);
    EXPECT_TRUE(mailbox.receive(item, 0));
    EXPECT_EQ(item, 2);
    EXPECT_TRUE(mailbox.receive(item, 0));
    EXPECT_EQ(item, 3);
}

TEST(MailboxTest, OverCapacityDropsOldestItem) {
    Mailbox<int> mailbox(2);
    mailbox.send(1);
    mailbox.send(2);
    mailbox.send(3);  // should drop 1

    int item = 0;
    EXPECT_TRUE(mailbox.receive(item, 0));
    EXPECT_EQ(item, 2);
    EXPECT_TRUE(mailbox.receive(item, 0));
    EXPECT_EQ(item, 3);
    EXPECT_FALSE(mailbox.receive(item, 0));
}
