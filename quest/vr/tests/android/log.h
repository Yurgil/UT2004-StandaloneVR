#pragma once
#define __android_log_print(mode,tag,...) do { if(verbose){printf(__VA_ARGS__);puts("");} }while(0)
