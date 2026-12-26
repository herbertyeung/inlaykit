#pragma once
#include "Properties.hpp"

namespace kit
{
struct Axis
{
    double start, end;
    float unit(double value) const;
    double at(float fraction) const;
};
struct PlotDomain
{
    Axis time, value;
    Point unit(Point p) const
    {
        return {time.unit(p.x), value.unit(p.y)};
    }
    Point at(Point p) const
    {
        return {float(time.at(p.x)), float(value.at(p.y))};
    }
    void paintKeys(Canvas &, Color, std::span<const Point>) const;
};
struct RangeSlider
{
    NumericInput &value;
    void set(float fraction);
    void paint(Canvas &, const Palette &) const;
};
struct AngleDial
{
    float low, high;
    NumericInput &value;
    void paint(Canvas &, const Palette &) const;
    void move(Point normalized);
};
void drawSwitch(Canvas &, const Palette &, bool checked);
struct Lane
{
    std::vector<float> keys;
    bool highlight = false;
};
struct DopeSheet
{
    void paint(Canvas &, const Palette &, std::span<const Lane>, float phase, float headerDp) const;
    int row(Canvas &, float screenY, int count, float headerDp) const;
};
struct Series
{
    std::vector<Point> knots;
    float sample(float time) const;
    void paint(Canvas &, Color, bool handles = true) const;
    int nearest(Point p) const;
    void move(int index, Point point);
};
void drawGrid(Canvas &, Color, int columns, int rows);
} // namespace kit
