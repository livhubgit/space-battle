#pragma once

class Finishable {
public:
    virtual ~Finishable() = default;
    virtual void finish() = 0;
};