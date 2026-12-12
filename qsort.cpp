
#include "header.h"
#include <algorithm>
#include <execution>
#include <stdio.h>
#include <stdlib.h>

void test1(long* Arr, unsigned elemNum){
  random_array(Arr, elemNum);
  unsigned long t0 = getClockTime();
  std::sort(std::execution::par, Arr, Arr + elemNum, [](const long& a, const long& b){
    return a < b;
  });
  unsigned long t1 = getClockTime();
  printf("time %lu\n", t1 -t0);
  unsigned ok = array_is_sorted(Arr, elemNum);
  printf("result: %s\n", ok ? "succ" : "fail");
}

int main(int argc, char *argv[]) {
  if (argc < 3) {
    fprintf(stderr, "Usage: %s <elemNum> <threadNum>\n", argv[0]);
    exit(1);
  }
  unsigned elemNum = atoi(argv[1]);
  unsigned threadNum = atoi(argv[2]);
  long* Arr = (long*)malloc(elemNum * sizeof(long));
  test1(Arr, elemNum);
  free(Arr);
  return 0;
}
