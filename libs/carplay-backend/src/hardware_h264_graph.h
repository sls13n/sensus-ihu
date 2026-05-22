#ifndef HARDWARE_H264_GRAPH_H
#define HARDWARE_H264_GRAPH_H

typedef struct HardwareH264Graph HardwareH264Graph;

HardwareH264Graph *hardware_h264_graph_create(void);
void hardware_h264_graph_destroy(HardwareH264Graph *graph);
int hardware_h264_graph_open(HardwareH264Graph *graph,
                             unsigned long width,
                             unsigned long height);
int hardware_h264_graph_push_avcc(HardwareH264Graph *graph,
                                  const unsigned char *data,
                                  unsigned long length,
                                  unsigned long pts_low,
                                  unsigned long pts_high);
void hardware_h264_graph_close(HardwareH264Graph *graph);
unsigned long hardware_h264_graph_frames(HardwareH264Graph *graph);
int hardware_h264_renderer_pattern_run(unsigned long width,
                                       unsigned long height,
                                       unsigned long duration_ms);
int hardware_h264_physmem_alloc_probe(unsigned long size);
int hardware_h264_localmem_map_probe(unsigned long size);

#endif
