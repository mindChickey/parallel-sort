
#include <pthread.h>
#include <string.h>
#include "header.h"
#include "radixsort.h"

#define MSD_CUTOFF 128

static void insertion_sort(T* a, unsigned n){
  for(unsigned i = 1; i < n; i++){
    T x = a[i];
    unsigned j = i;
    while(j > 0 && a[j-1] > x){
      a[j] = a[j-1];
      j--;
    }
    a[j] = x;
  }
}

/* Sort src[0..len) by bits [0, bit_pos) and leave the result in
 * out[offset..offset+len).  src and scratch are the same region in the two
 * buffers, so partition passes alternate between them. */
static void serial_msd(T* src, T* scratch, T* out, unsigned offset, unsigned len, unsigned bit_pos){
  if(bit_pos == 0){
    /* All remaining bits are equal, the range is already in order. */
    if(src != out + offset){
      memcpy(out + offset, src, len * sizeof(T));
    }
    return;
  }
  if(len <= MSD_CUTOFF){
    insertion_sort(src, len);
    if(src != out + offset){
      memcpy(out + offset, src, len * sizeof(T));
    }
    return;
  }

  unsigned counts[BUCKET_COUNT] = {0};
  unsigned starts[BUCKET_COUNT];

  for(unsigned i = 0; i < len; i++){
    counts[(src[i] >> (bit_pos - BUCKET_BITS)) & BUCKET_BITMASK]++;
  }
  unsigned used = 0;
  for(unsigned b = 0; b < BUCKET_COUNT; b++){
    used += counts[b] != 0;
  }
  if(used == 1){
    /* Every element has the same digit here, skip the move. */
    serial_msd(src, scratch, out, offset, len, bit_pos - BUCKET_BITS);
    return;
  }

  unsigned sum = 0;
  for(unsigned b = 0; b < BUCKET_COUNT; b++){
    starts[b] = sum;
    sum += counts[b];
  }
  for(unsigned i = 0; i < len; i++){
    unsigned b = (src[i] >> (bit_pos - BUCKET_BITS)) & BUCKET_BITMASK;
    scratch[starts[b]++] = src[i];
  }

  unsigned off = 0;
  for(unsigned b = 0; b < BUCKET_COUNT; b++){
    unsigned n = counts[b];
    if(n > 1){
      serial_msd(scratch + off, src + off, out, offset + off, n, bit_pos - BUCKET_BITS);
    } else if(n == 1 && scratch + off != out + offset + off){
      out[offset + off] = scratch[off];
    }
    off += n;
  }
}

/* First bucket whose end offset is greater than target, i.e. the start of the
 * bucket containing element position target. */
static unsigned bucket_boundary(const unsigned* ends, unsigned long long target){
  unsigned lo = 0, hi = BUCKET_COUNT;
  while(lo < hi){
    unsigned mid = (lo + hi) / 2;
    if(ends[mid] <= target){
      lo = mid + 1;
    } else {
      hi = mid;
    }
  }
  return lo;
}

void* msd_radix_sort_thread(void* arg){
  thread_info* info = (thread_info*)arg;
  unsigned threadNum = context.threadNum;
  unsigned bit_pos = context.topBit;
  info->currentArray = getSection(info->arr, context.elemNum, threadNum, info->index);

  countBit(info, bit_pos - BUCKET_BITS);
  pthread_barrier_wait(&context.barrier);

  unsigned indices[BUCKET_COUNT];
  getIndices(info->index, indices);
  moveValues(info, bit_pos - BUCKET_BITS, indices);

  pthread_barrier_wait(&context.barrier);

  unsigned bounds[BUCKET_COUNT];
  getIndices(threadNum, bounds);

  unsigned lo = bucket_boundary(bounds, (unsigned long long)info->index * context.elemNum / threadNum);
  unsigned hi = bucket_boundary(bounds, (unsigned long long)(info->index + 1) * context.elemNum / threadNum);

  unsigned off = lo == 0 ? 0 : bounds[lo-1];
  for(unsigned b = lo; b < hi; b++){
    unsigned end = bounds[b];
    unsigned len = end - off;
    if(len > 1){
      serial_msd(info->brr + off, info->arr + off, info->brr, off, len, bit_pos - BUCKET_BITS);
    }
    off = end;
  }
  return NULL;
}

T* msd_radix_sort(T* Arr, T* Brr, unsigned elemNum, unsigned threadNum) {
  T max = 0;
  for(unsigned i = 0; i < elemNum; i++){
    if(Arr[i] > max) max = Arr[i];
  }

  unsigned bit_pos = 0;
  while(max != 0 && bit_pos < BITS){
    bit_pos += BUCKET_BITS;
    max >>= BUCKET_BITS;
  }
  context.topBit = bit_pos;

  if(elemNum == 0) return Brr;
  if(bit_pos == 0){
    memcpy(Brr, Arr, elemNum * sizeof(T));
    return Brr;
  }
  return radix_sort1(Arr, Brr, elemNum, threadNum, msd_radix_sort_thread);
}
