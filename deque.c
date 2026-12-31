#include <assert.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>

struct node {
  int val;
  struct node *next;
  struct node *prev;
};

typedef struct node Node;

typedef struct {
  Node *head;
  Node *end;
  size_t size;
} Deque;

Deque *deque_create() {
  Deque *deque = malloc(sizeof(*deque));
  Node *head = malloc(sizeof(*head));
  Node *end = malloc(sizeof(*end));
  head->next = end;
  end->prev = head;

  *deque = (Deque){
      .head = head,
      .end = end,
      .size = 0,
  };
  return deque;
}

size_t deque_size(Deque *d) { return d->size; }

void deque_push_front(Deque *d, int val) {
  Node *node = malloc(sizeof(*node));
  *node = (Node){
      .val = val,
      .next = d->head->next,
      .prev = d->head,
  };
  d->head->next->prev = node;
  d->head->next = node;
  d->size++;
}

void deque_push_back(Deque *d, int val) {
  Node *node = malloc(sizeof(*node));
  *node = (Node){
      .val = val,
      .next = d->end,
      .prev = d->end->prev,
  };
  d->end->prev->next = node;
  d->end->prev = node;
  d->size++;
}

int deque_pop_front(Deque *d) {
  assert(d->size > 0);
  Node *target = d->head->next;
  int retval = target->val;

  d->head->next = target->next;
  target->next->prev = d->head;
  d->size--;

  free(target);
  return retval;
}

int deque_pop_back(Deque *d) {
  assert(d->size > 0);
  Node *target = d->end->prev;
  int retval = target->val;

  d->end->prev = target->prev;
  target->prev->next = d->end;
  d->size--;

  free(target);
  return retval;
}

int deque_front(Deque *d) {
  assert(d->size > 0);
  return d->head->next->val;
}

int deque_back(Deque* d) {
  assert(d->size > 0);
  return d->end->prev->val;
}

void deque_free(Deque *d) {
  while (d->size > 0) {
    deque_pop_back(d);
  }
  free(d->head);
  free(d->end);
  free(d);
}