// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 DOMCore contributors.

#pragma once

#include <memory>

namespace dom {
class Document;
class Node;
}

extern "C" {
struct dom_node {
    std::shared_ptr<dom::Document> anchor;
    dom::Node* node;
    int refs;
};
}
