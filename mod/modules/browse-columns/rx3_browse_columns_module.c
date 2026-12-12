/* SPDX-License-Identifier: MPL-2.0 */
#include "../core/api/rx3_module_api.h"
#include "rx3_browse_columns_feature.h"
static const uint16_t bpm[]={'B','P','M',0},key[]={'K','E','Y',0},artist[]={'A','R','T','I','S','T',0},duration[]={'T','I','M','E',0},rating[]={'R','A','T','I','N','G',0};
static int start(const struct rx3_services *services)
{
    framework=services;choice.field=13;choice.caption=bpm;
    const char *s=framework->settings->value("browse-columns.column");
    if(s && s[0]=='7' && !s[1]){choice.field=7;choice.caption=artist;}
    else if(s && s[0]=='1' && s[1] && !s[2]) {
        if(s[1]=='0'){choice.field=10;choice.caption=rating;}
        else if(s[1]=='1'){choice.field=11;choice.caption=duration;}
        else if(s[1]=='5'){choice.field=15;choice.caption=key;}
    }
    return column_start();
}
RX3_MODULE(rx3_browse_columns_module, .name="browse-columns", .start=start, .stop=column_stop);
