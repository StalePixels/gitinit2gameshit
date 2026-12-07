#include "text/text.h"

uint8_t sp_txt_wrap_point(const char *str, uint8_t width)
{
    uint8_t length = 0;
    uint8_t cut;

    while (str[length] && str[length] != '\n' && length != width) length++;

    cut = length;
    if (length == width && str[length] && str[length] != ' ' && str[length] != '\n') {
        while (cut && str[cut] != ' ') cut--;
        if (!cut) cut = length;
    }
    return cut;
}
