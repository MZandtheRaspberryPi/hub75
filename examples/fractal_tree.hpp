#pragma once

#include <cmath>
#include <queue>
#include "pico_graphics.hpp"

using namespace pimoroni;

struct Point3 {float x; float y; float z;};

struct Color {uint8_t r; uint8_t g; uint8_t b;};

struct Line3d {Point3 start; Point3 end; Color color;};

template <uint32_t W, uint32_t H, uint32_t N_LVLS>
class FractalTree : public PicoGraphics_PenRGB888
{
private:
    alignas(4) uint8_t pixel_buf_[W * H * sizeof(uint32_t)];

    // N_LVLS is how many recursions to do after starting line. 1, would have 1 lines to draw. 2 would have 3 to draw. 3 would have 7 to draw. 
    // we will store 3d coordinates for each line, the start and end
    
    const static uint32_t n_lines_ = (1 << N_LVLS) - 1;
    Line3d line_coords_[n_lines_];
    float d_theta_;
    float line_len_;
    float len_lvl_coeff_;

public:
    explicit FractalTree(float d_theta = M_PI / 4, float line_len = 0.3, float len_lvl_coeff = 0.8) : PicoGraphics_PenRGB888(W, H, pixel_buf_)
    {
        d_theta_ = d_theta;
        line_len_ = line_len;
        len_lvl_coeff_ = len_lvl_coeff;
        // let's do everything in 1.0 to 1.0 coords then scale by N_PIXELS?
        // use a queue, for each level throw start points into queue, and throw end points back in...
        // use 2 queues, to keep track of levels
        std::queue<Line3d> q1;
        std::queue<Line3d> q2;

        Color cur_color = Color(0, 255, 0);

        Line3d first = {Point3{0.5, 0.0, 0.0}, Point3{0.5, line_len_, 0.0}, cur_color};
        q1.push(first);

        uint32_t cur_lvl = 0;
        uint32_t line_idx = 0;
        while (cur_lvl < N_LVLS)
        {
            float new_len = pow(len_lvl_coeff_, 2 + cur_lvl) * line_len_;
            while (!q1.empty())
            {
                Line3d prior = q1.front();
                q1.pop();

                line_coords_[line_idx] = prior;
                line_idx += 1;

                float cur_theta = atan2(prior.end.y - prior.start.y, prior.end.x - prior.start.x);

                float left_theta = cur_theta + d_theta;
                float right_theta = cur_theta - d_theta;


                Point3 left_end = {prior.end.x + new_len * cos(left_theta), prior.end.y + new_len * sin(left_theta), 0.0};
                Point3 right_end = {prior.end.x + new_len * cos(right_theta), prior.end.y + new_len * sin(right_theta), 0.0};

                if (cur_lvl == N_LVLS - 2){
                    cur_color = Color(255, 0, 0);
                }

                Line3d left = {prior.end, left_end, cur_color};
                Line3d right = {prior.end, right_end, cur_color};
                q2.push(left);
                q2.push(right);
            }
            cur_lvl += 1;
            while (!q2.empty())
            {
                q1.push(q2.front());
                q2.pop();
            }
        }


        set_pen(0);
        clear();

        for (uint32_t i = 0; i < n_lines_; i++)
        {
            Line3d l = line_coords_[i];

            set_pen(l.color.r, l.color.g, l.color.b);

            Point start_p = Point(static_cast<uint32_t>(l.start.x * W), static_cast<uint32_t>(l.start.y * H));
            Point end_p = Point(static_cast<uint32_t>(l.end.x * W), static_cast<uint32_t>(l.end.y * H));

            line(start_p, end_p); 

        }

    }

};