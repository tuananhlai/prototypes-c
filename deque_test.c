#include "deque.c"
#include "utest.h"

UTEST(deque, op) {
  Deque *d = deque_create();
  ASSERT_EQ(deque_size(d), 0);

  deque_push_front(d, 10);
  ASSERT_EQ(deque_size(d), 1);
  ASSERT_EQ(deque_front(d), 10);
  ASSERT_EQ(deque_back(d), 10);

  deque_push_back(d, 20);
  ASSERT_EQ(deque_size(d), 2);
  ASSERT_EQ(deque_front(d), 10);
  ASSERT_EQ(deque_back(d), 20);

  ASSERT_EQ(deque_pop_front(d), 10);
  ASSERT_EQ(deque_size(d), 1);

  ASSERT_EQ(deque_pop_back(d), 20);
  ASSERT_EQ(deque_size(d), 0);

  deque_free(d);
}

UTEST_MAIN()