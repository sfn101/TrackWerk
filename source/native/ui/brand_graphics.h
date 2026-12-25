// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ui/canvas.h"
#include "ui/helpers.h"
#include "ui/trackwerk_art.h"
#include <algorithm>

namespace pt::ui::brand {

// The same original stacked TW silhouette as the vector app-icon study.
inline void mark(Canvas& c,int x,int y,int size,Argb ink,Argb secondary) {
    const int m=std::max(12,size);
    for(int layer=0;layer<2;++layer)for(int row=0;row<32;++row){
        const auto bits=art::markLayers[layer][row];
        const int top=y+row*m/32,height=(row+1)*m/32-row*m/32;
        if(!height)continue;
        for(int col=0;col<32;){
            if(!(bits&(uint32_t(1)<<(31-col)))){++col;continue;}
            int end=col+1;while(end<32&&(bits&(uint32_t(1)<<(31-end))))++end;
            c.fill_rect(x+col*m/32,top,end*m/32-col*m/32,height,layer?secondary:ink);col=end;
        }
    }
}

inline bool expressive_material(const Theme& t) { return t.surfaceStyle>=12; }

} // namespace pt::ui::brand
