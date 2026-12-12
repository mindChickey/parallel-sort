
#include <pthread.h>
#include <string.h>
#include "radixsort.h"

/* Buckets at or below this many elements are finished with LSD, so the
 * remaining passes run on a cache-resident range. */
#define LSD_CUTOFF 16384

static void lsd_range(T* src, T* scratch, T* out, unsigned len, unsigned bit_pos){
  for(unsigned bit = 0; bit < bit_pos; bit += BUCKET_BITS){
    unsigned counts[BUCKET_COUNT] = {0};
    unsigned starts[BUCKET_COUNT];

    for(unsigned i = 0; i < len; i++){
      counts[(src[i] >> bit) & BUCKET_BITMASK]++;
    }
    unsigned sum = 0;
    for(unsigned b = 0; b < BUCKET_COUNT; b++){
      starts[b] = sum;
      sum += counts[b];
    }
    for(unsigned i = 0; i < len; i++){
      unsigned b = (src[i] >> bit) & BUCKET_BITMASK;
      scratch[starts[b]++] = src[i];
    }
    T* tmp = src;
    src = scratch;
    scratch = tmp;
  }
  if(src != out){
    memcpy(out, src, (size_t)len * sizeof(T));
  }
}

/* Sort src[0..len) by bits [0, bit_pos), leaving the result in out[0..len).
 * MSD partitions until a bucket fits the LSD cutoff, then LSD finishes it. */
static void serial_msd_lsd(T* src, T* scratch, T* out, unsigned len, unsigned bit_pos){
  if(bit_pos == 0 || len <= 1){
    if(src != out && len != 0){
      memcpy(out, src, (size_t)len * sizeof(T));
    }
    return;
  }
  if(len <= LSD_CUTOFF){
    lsd_range(src, scratch, out, len, bit_pos);
    return;
  }

  unsigned shift = bit_pos - BUCKET_BITS;
  unsigned counts[BUCKET_COUNT] = {0};
  unsigned starts[BUCKET_COUNT];

  for(unsigned i = 0; i < len; i++){
    counts[(src[i] >> shift) & BUCKET_BITMASK]++;
  }
  unsigned used = 0;
  for(unsigned b = 0; b < BUCKET_COUNT; b++){
    used += counts[b] != 0;
  }
  if(used == 1){
    serial_msd_lsd(src, scratch, out, len, bit_pos - BUCKET_BITS);
    return;
  }

  unsigned sum = 0;
  for(unsigned b = 0; b < BUCKET_COUNT; b++){
    starts[b] = sum;
    sum += counts[b];
  }
  for(unsigned i = 0; i < len; i++){
    unsigned b = (src[i] >> shift) & BUCKET_BITMASK;
    scratch[starts[b]++] = src[i];
  }

  unsigned off = 0;
  for(unsigned b = 0; b < BUCKET_COUNT; b++){
    unsigned n = counts[b];
    if(n > 1){
      serial_msd_lsd(scratch + off, src + off, out + off, n, bit_pos - BUCKET_BITS);
    } else if(n == 1 && scratch + off != out + off){
      out[off] = scratch[off];
    }
    off += n;
  }
}

/* First bucket whose end offset is greater than target. */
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

void* msd_lsd_radix_sort_thread(void* arg){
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
    if(len > 0){
      serial_msd_lsd(info->brr + off, info->arr + off, info->brr + off, len, bit_pos - BUCKET_BITS);
    }
    off = end;
  }
  return NULL;
}

T* msd_lsd_radix_sort(T* Arr, T* Brr, unsigned elemNum, unsigned threadNum) {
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
  return radix_sort1(Arr, Brr, elemNum, threadNum, msd_lsd_radix_sort_thread);
}
