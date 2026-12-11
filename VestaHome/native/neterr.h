// neterr.h - VestaHome: a vhttp error (VestaCore vhttp.h NET_*) as text, for the screen and the log.
#pragma once
#include "vhttp.h"

static const wchar_t* NetErrorText(int err)
{
    switch (err) {
    case NET_DNS:     return L"нет сети (DNS)";
    case NET_CONNECT: return L"сервер не отвечает";
    case NET_TIMEOUT: return L"обрыв связи";
    case NET_HTTP:    return L"ошибка сервера";
    case NET_TLS:     return L"ошибка HTTPS";
    case NET_MEMORY:  return L"мало памяти";
    }
    return L"";
}
