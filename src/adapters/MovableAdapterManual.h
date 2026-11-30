// MovableAdapter.h
#pragma once
#include <memory>
#include "Movable.h"
#include "Ioc/Ioc.h"
#include <any>
#include <vector>
#include "commands/Command.h"
#include "Vector.h"

using Args = std::vector<std::any>;

class MovableAdapter : public Movable
{
    std::shared_ptr<void> m_obj;

public:
    explicit MovableAdapter(std::shared_ptr<void> obj) : m_obj(std::move(obj)) {}

    Vector getPosition() const override
    {
        return Ioc::Resolve<Vector>("Movable.position.get", std::vector<std::any>{m_obj});
    }
    Vector getVelocity() const override
    {
        return Ioc::Resolve<Vector>("Movable.velocity.get", std::vector<std::any>{m_obj});
    }
    void setPosition(Vector newPosition) override
    {
        Ioc::Resolve<CommandPtr>("Movable.position.set", Args{m_obj, newPosition})->execute();

    }
};