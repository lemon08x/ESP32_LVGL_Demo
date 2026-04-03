#include "navigator.h"
#include <Arduino.h>

PageNavigator *g_nav = nullptr;

void PageNavigator::navigate(PageId page) {
    if (top_ < MAX_STACK) stack_[top_++] = page;
}

void PageNavigator::back() {
    if (top_ > 0) top_--;
}

void PageNavigator::reset() {
    top_ = 0;
}

PageId PageNavigator::current() const {
    if (top_ > 0) return stack_[top_ - 1];
    return PageId::Dashboard;
}
