
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "radixsort.h"
#include "header.h"

long nums0[] = {0x17, 0x16, 0x9, 0x21}; 
long nums1[] = {0x3, 0x1, 0x2, 0x8}; 
ArrayT arrs[2] = {{nums0, 4}, {nums1, 4}};

void* merge_radix_sort_thread(void* arg){
  thread_info* info = (thread_info*)arg;
  info->currentArray = arrs[info->index];
  radix_sort_thread(info);
  return NULL;
}

int main1(){
  long Arr[8] = {0x17, 0x16, 0x9, 0x21, 0x3, 0x1, 0x2, 0x8};
  long Brr[8];
  // long* order = radix_sort1(Arr, Brr, 8, 2, merge_radix_sort_thread);
  long* order = msd_radix_sort(Arr, Brr, 8, 2);
  print_larray(order, 8);
  printf("result: %s\n", array_is_sorted(order, 8) ? "succ" : "fail");
  return 0;
}

typedef long* (*FT)(long* Arr, long* Brr, unsigned elemNum, unsigned threadNum);

/* Deterministic input, so every algorithm sorts the same data without needing
 * a third copy of the array in memory.  glibc random() only returns 31 bits,
 * so the original random_array test data was 31-bit; match that here. */
static void fill_input(long* Arr, unsigned elemNum){
  unsigned long long x = 88172645463325252ULL;
  for(unsigned i = 0; i < elemNum; i++){
    x ^= x << 13; x ^= x >> 7; x ^= x << 17;
    Arr[i] = (long)(x & ((1ULL << 31) - 1));
  }
}

void test1(const char* name, FT f, long* Arr, long* Brr, unsigned elemNum, unsigned threadNum){
  unsigned long t0 = getClockTime();
  long* order = f(Arr, Brr, elemNum, threadNum);
  unsigned long t1 = getClockTime();
  printf("%s: time %lu\n", name, t1 -t0);
  unsigned ok = array_is_sorted(order, elemNum);
  printf("%s: result: %s\n", name, ok ? "succ" : "fail");
}

int main(int argc, char *argv[]) {
  if (argc < 3) {
    fprintf(stderr, "Usage: %s <elemNum> <threadNum>\n", argv[0]);
    exit(1);
  }
  unsigned elemNum = atoi(argv[1]);
  unsigned threadNum = atoi(argv[2]);
  long* Arr = malloc(elemNum * sizeof(long));
  long* Brr = malloc(elemNum * sizeof(long));
  if(elemNum > 0) memset(Brr, 0, elemNum * sizeof(long));

  fill_input(Arr, elemNum);
  test1("lsd", radix_sort, Arr, Brr, elemNum, threadNum);
  fill_input(Arr, elemNum);
  test1("msd", msd_radix_sort, Arr, Brr, elemNum, threadNum);
  fill_input(Arr, elemNum);
  test1("msd+lsd", msd_lsd_radix_sort, Arr, Brr, elemNum, threadNum);

  free(Arr);
  free(Brr);
  return 0;
}
