// MovableAdapter.h
#pragma once
#include <memory>
#include "Rotable.h"
#include "Ioc/Ioc.h"
#include <any>
#include <vector>
#include "commands/Command.h"
#include "Angle.h"

using Args = std::vector<std::any>;

class RotableAdapter : public Rotable
{
    std::shared_ptr<void> m_obj;

public:
    explicit RotableAdapter(std::shared_ptr<void> obj) : m_obj(std::move(obj)) {}

    Angle getAngle() const override
    {
        return Ioc::Resolve<Angle>("Rotable.angle.get", std::vector<std::any>{m_obj});
    }
    Angle getAngularVelocity() const override
    {
        return Ioc::Resolve<Angle>("Rotable.angularVelocity.get", std::vector<std::any>{m_obj});
    }
    void setAngle(Angle newAngle) override
    {
        Ioc::Resolve<CommandPtr>("Rotable.angle.set", Args{m_obj, newAngle})->execute();

    }
};