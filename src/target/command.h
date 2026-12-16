#ifndef PURVIEW_TARGET_COMMAND_H
#define PURVIEW_TARGET_COMMAND_H

#include "kernel/kernel.h"

int target_command(Kernel *k, size_t slot, const char *cmd, int argc, char **argv);
int byte_profile(Kernel *k,size_t slot,const char *cmd,int argc,char **argv);

#endif
