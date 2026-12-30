/*
  sleepfor.c
  
  pause for some milliseconds
  */

#include <sys/types.h>
#include <sys/timeb.h>
#include "sleepfor.h"

void sleepfor(int msec)
{
  struct timeb timebefore, timenow;
  
  ftime(&timebefore);
  
  do
    {
      ftime(&timenow);
    }
  while (timenow.millitm < timebefore.millitm + msec &&
	 timenow.time <= timebefore.time);
}
