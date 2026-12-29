// SPDX-License-Identifier: Apache-2.0
#include "shakti.h"
#include "shakti_internal.h"
#include "vec_kernels.h"
#include "input.h"
#include <errno.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <sys/stat.h>
#ifndef _WIN32
#include <unistd.h>
#endif
extern V *bi_fread(V**,in);
extern V *bi_fwrite(V**,in);
extern V *bi_readlines(V**,in);
extern V *bi_listdir(V**,in);
extern V *bi_walk(V**,in);
extern V *bi_stat(V**,in);
extern V *bi_path_join(V**,in);
extern V *bi_path_exists(V**,in);
extern V *bi_path_isdir(V**,in);
extern V *bi_path_isfile(V**,in);
extern V *bi_path_basename(V**,in);
extern V *bi_path_dirname(V**,in);
extern V *bi_path_splitext(V**,in);
extern V *bi_getcwd(V**,in);
extern V *bi_mkdir(V**,in);
extern V *bi_getenv(V**,in);
extern V *bi_sh(V**,in);
extern V *bi_machine(V**,in);
extern V *bi_re_findall(V**,in);
extern V *bi_re_sub(V**,in);
extern V *bi_re_match(V**,in);
extern V *bi_re_split(V**,in);
extern V *bi_json_loads(V**,in);
extern V *bi_json_dumps(V**,in);
extern V *bi_json_load(V**,in);
extern V *bi_json_dump(V**,in);
extern V *bi_any(V**,in);
extern V *bi_all(V**,in);
extern V *bi_isinstance(V**,in);
extern V *bi_hasattr(V**,in);
extern V *bi_getattr(V**,in);
extern V *bi_chr(V**,in);
extern V *bi_char(V**,in);
extern V *bi_ord(V**,in);
extern V *bi_hex(V**,in);
extern V *bi_dict(V**,int nargs,V**,V**,int nkw);
extern V *bi_ktable(V**,int nargs,V**,V**,int nkw);
extern V *bi_set(V**,in);
extern V *vec_cmp(V*,V*,int);
extern int is_truthy(V *v);
extern V *bi_talk_listen(V**,in);
extern V *bi_talk_set_locale(V**,in);
extern V *bi_talk_set_model(V**,in);
extern V *bi_synth_open(V**,in);
extern V *bi_synth_open_audio(V**,in);
extern V *bi_synth_step_pos(V**,in);
extern V *bi_synth_spectrum(V**,in);
extern V *bi_synth_close(V**,in);
extern V *bi_synth_alive(V**,in);
extern V *bi_synth_tick(V**,in);
extern V *bi_synth_set_steps(V**,in);
extern V *bi_synth_steps(V**,in);
extern V *bi_synth_set_metro(V**,in);
extern V *bi_synth_metro_on(V**,in);
extern V *bi_synth_set_metro_sound(V**,in);
extern V *bi_synth_metro_sound(V**,in);
extern V *bi_synth_set_mute(V**,in);
extern V *bi_synth_mute_on(V**,in);
extern V *bi_synth_note_on(V**,in);
extern V *bi_synth_note_off(V**,in);
extern V *bi_synth_set_bpm(V**,in);
extern V *bi_synth_bpm(V**,in);
extern V *bi_synth_set_tuning(V**,in);
extern V *bi_synth_tuning(V**,in);
extern V *bi_synth_set_level(V**,in);
extern V *bi_synth_level(V**,in);
extern V *bi_synth_set_cutoff(V**,in);
extern V *bi_synth_cutoff(V**,in);
extern V *bi_synth_set_reso(V**,in);
extern V *bi_synth_reso(V**,in);
extern V *bi_synth_set_attack(V**,in);
extern V *bi_synth_attack(V**,in);
extern V *bi_synth_set_decay(V**,in);
extern V *bi_synth_decay(V**,in);
extern V *bi_synth_set_sustain(V**,in);
extern V *bi_synth_sustain(V**,in);
extern V *bi_synth_set_release(V**,in);
extern V *bi_synth_release(V**,in);
extern V *bi_synth_set_reverb(V**,in);
extern V *bi_synth_reverb(V**,in);
extern V *bi_synth_set_pitch_bend(V**,in);
extern V *bi_synth_pitch_bend(V**,in);
extern V *bi_synth_set_mod(V**,in);
extern V *bi_synth_mod(V**,in);
extern V *bi_synth_set_seq_row(V**,in);
extern V *bi_synth_play(V**,in);
extern V *bi_synth_playing(V**,in);
extern V *bi_synth_mouse_press(V**,in);
extern V *bi_synth_mouse_release(V**,in);
extern V *bi_synth_set_viz(V**,in);
extern V *bi_synth_viz_mode(V**,in);
extern V *bi_synth_set_skin(V**,in);
extern V *bi_synth_skin(V**,in);
extern V *bi_synth_set_preset(V**,in);
extern V *bi_synth_preset(V**,in);
extern V *bi_synth_preset_name(V**,in);
extern V *bi_synth_vu(V**,in);
extern V *bi_synth_load_sample(V**,in);
extern V *bi_synth_sample_loaded(V**,in);
extern V *bi_synth_sample_name(V**,in);
extern V *bi_synth_set_row_note(V**,in);
extern V *bi_synth_row_note(V**,in);
extern V *bi_synth_looper_rec(V**,in);
extern V *bi_synth_looper_play(V**,in);
extern V *bi_synth_looper_clear(V**,in);
extern V *bi_synth_looper_overdub(V**,in);
extern V *bi_synth_looper_rec_on(V**,in);
extern V *bi_synth_looper_play_on(V**,in);
extern V *bi_synth_looper_has_loop(V**,in);
extern V *bi_gfx_open(V**,in);
extern V *bi_gfx_close(V**,in);
extern V *bi_gfx_alive(V**,in);
extern V *bi_gfx_available(V**,in);
extern V *bi_gfx_tick(V**,in);
extern V *bi_gfx_sync_keys(V**,in);
extern V *bi_gfx_clear(V**,in);
extern V *bi_gfx_fill_rect(V**,in);
extern V *bi_gfx_line(V**,in);
extern V *bi_gfx_fill_circle(V**,in);
extern V *bi_gfx_click_pending(V**,in);
extern V *bi_gfx_click_x(V**,in);
extern V *bi_gfx_click_y(V**,in);
extern V *bi_gfx_consume_click(V**,in);
extern V *bi_gfx_mouse_x(V**,in);
extern V *bi_gfx_mouse_y(V**,in);
extern V *bi_gfx_mouse_down(V**,in);
extern V *bi_gfx_text(V**,in);
extern V *bi_gfx_text_width(V**,in);
extern V *bi_gfx_copy_rect(V**,in);
#ifdef SHAKTI_HAVE_SONICPI
extern V *bi_sonicpi_bpm(V**,in);
extern V *bi_sonicpi_configure(V**,in);
extern V *bi_sonicpi_play(V**,in);
extern V *bi_sonicpi_send(V**,in);
extern V *bi_sonicpi_stop(V**,in);
extern V *bi_sonicpi_synth(V**,in);
#endif
#ifdef SHAKTI_HAVE_DSP
extern V *bi_dsp_ratio_freq(V**,in);
extern V *bi_dsp_ratio_cents(V**,in);
extern V *bi_dsp_ratio_reduce(V**,in);
extern V *bi_dsp_perfect7(V**,in);
extern V *bi_dsp_degree_freq(V**,in);
extern V *bi_dsp_et_cents(V**,in);
extern V *bi_dsp_et_delta(V**,in);
#endif
#ifdef SHAKTI_HAVE_STEM
extern V *bi_stem_open(V**,in);
extern V *bi_stem_close(V**,in);
extern V *bi_stem_alive(V**,in);
extern V *bi_stem_process(V**,in);
extern V *bi_stem_set_gains(V**,in);
extern V *bi_stem_gains(V**,in);
extern V *bi_stem_latency_ms(V**,in);
extern V *bi_stem_mix(V**,in);
extern V *bi_stem_separate_file(V**,in);
extern V *bi_stem_info(V**,in);
extern V *bi_stem_load_ml(V**,in);
extern V *bi_stem_unload_ml(V**,in);
extern V *bi_stem_ml_info(V**,in);
extern V *bi_stem_write_ml_synth(V**,in);
extern V *bi_stem_ml_spike(V**,in);
extern V *bi_stem_separate_file_ml(V**,in);
extern V *bi_stem_si_sdr(V**,in);
extern V *bi_stem_write_wav(V**,in);
extern V *bi_stem_read_wav(V**,in);
#endif
#ifdef SHAKTI_HAVE_PDF
extern V *bi_pdf_create(V**,in);
extern V *bi_pdf_add_page(V**,in);
extern V *bi_pdf_text_at(V**,in);
extern V *bi_pdf_save(V**,in);
extern V *bi_pdf_open(V**,in);
extern V *bi_pdf_page_count(V**,in);
extern V *bi_pdf_info(V**,in);
extern V *bi_pdf_text(V**,in);
extern V *bi_pdf_close(V**,in);
#endif
#ifdef SHAKTI_HAVE_MIDI
extern V *bi_midi_open(V**,in);
extern V *bi_midi_close(V**,in);
extern V *bi_midi_alive(V**,in);
extern V *bi_midi_backend(V**,in);
extern V *bi_midi_list(V**,in);
extern V *bi_midi_connect(V**,in);
extern V *bi_midi_disconnect(V**,in);
extern V *bi_midi_note_on(V**,in);
extern V *bi_midi_note_off(V**,in);
extern V *bi_midi_cc(V**,in);
extern V *bi_midi_program(V**,in);
extern V *bi_midi_raw(V**,in);
extern V *bi_midi_poll(V**,in);
#endif
#ifdef SHAKTI_HAVE_IEFS
#include "iefs_format.h"
#include "iefs_io.h"
#include "iefs_map.h"
#include "codec.h"
#ifdef SHAKTI_HAVE_HDB
#include "hdb.h"
#endif
#ifdef SHAKTI_HAVE_HLD
#include "hld.h"
#endif
#endif
extern V *bi_ipc_accept(V**,in);
extern V *bi_ipc_close(V**,in);
extern V *bi_ipc_connect(V**,in);
extern V *bi_ipc_join(V**,in);
extern V *bi_ipc_listen(V**,in);
extern V *bi_ipc_poll(V**,in);
extern V *bi_ipc_publish(V**,in);
extern V *bi_ipc_recv(V**,in);
extern V *bi_ipc_recv_bin(V**,in);
extern V *bi_ipc_recv_msg(V**,in);
extern V *bi_ipc_recv_msg_nowait(V**,in);
extern V *bi_ipc_recv_nowait(V**,in);
extern V *bi_ipc_recv_nowait_bin(V**,in);
extern V *bi_ipc_recv_req(V**,in);
extern V *bi_ipc_recv_req_nowait(V**,in);
extern V *bi_ipc_rdma_available(V**,in);
extern V *bi_ipc_reply(V**,in);
extern V *bi_ipc_send(V**,in);
extern V *bi_ipc_send_async(V**,in);
extern V *bi_ipc_send_n(V**,in);
extern V *bi_ipc_send_sync(V**,in);
extern V *bi_ipc_set_nonblock(V**,in);
extern V *bi_ipc_shm_attach(V**,in);
extern V *bi_ipc_shm_broadcast_attach(V**,in);
extern V *bi_ipc_shm_broadcast_create(V**,in);
extern V *bi_ipc_shm_close(V**,in);
extern V *bi_ipc_shm_create(V**,in);
extern V *bi_ipc_shm_open(V**,in);
extern V *bi_ipc_shm_view(V**,in);
extern V *bi_graph_create(V**,in);
extern V *bi_graph_add(V**,in);
extern V *bi_graph_query(V**,in);
extern V *bi_graph_neighbors(V**,in);
extern V *bi_graph_path(V**,in);
extern V *bi_graph_from_table(V**,in);
extern V *bi_graph_to_table(V**,in);
extern V *bi_graph_count(V**,in);
extern V *bi_graph_clear(V**,in);
extern V *bi_rest_request(V**,in);
extern V *bi_rest_get(V**,in);
extern V *bi_rest_post(V**,in);
extern V *bi_rest_put(V**,in);
extern V *bi_rest_delete(V**,in);
extern V *bi_rest_listen(V**,in);
extern V *bi_rest_listen_tls(V**,in);
extern V *bi_rest_accept(V**,in);
extern V *bi_rest_read(V**,in);
extern V *bi_rest_write(V**,in);
extern V *bi_rest_close(V**,in);
extern V *bi_rest_set_nonblock(V**,in);
#ifdef SHAKTI_HAVE_WS
extern V *bi_ws_connect(V**,in);
extern V *bi_ws_accept(V**,in);
extern V *bi_ws_send(V**,in);
extern V *bi_ws_send_bin(V**,in);
extern V *bi_ws_recv(V**,in);
extern V *bi_ws_poll(V**,in);
extern V *bi_ws_close(V**,in);
extern V *bi_ws_set_nonblock(V**,in);
#else
static V *bi_ws_connect(V **a, in) { (void)a; (void)n; return v_err("ws: not available"); }
static V *bi_ws_accept(V **a, in) { (void)a; (void)n; return v_err("ws: not available"); }
static V *bi_ws_send(V **a, in) { (void)a; (void)n; return v_err("ws: not available"); }
static V *bi_ws_send_bin(V **a, in) { (void)a; (void)n; return v_err("ws: not available"); }
static V *bi_ws_recv(V **a, in) { (void)a; (void)n; return v_err("ws: not available"); }
static V *bi_ws_poll(V **a, in) { (void)a; (void)n; return v_err("ws: not available"); }
static V *bi_ws_close(V **a, in) { (void)a; (void)n; return v_err("ws: not available"); }
static V *bi_ws_set_nonblock(V **a, in) { (void)a; (void)n; return v_err("ws: not available"); }
#endif
#ifdef SHAKTI_HAVE_SERVER
extern V *bi_server_serve(V**,in,Env*);
#else
static V *bi_server_serve(V **a, in, Env *e) {
    (void)a; (void)n; (void)e;
    return v_err("server_serve: not available");
}
#endif
extern V *bi_pcm_open(V**,in);
extern V *bi_pcm_write(V**,in);
extern V *bi_pcm_close(V**,in);
static const char *BUILTINS[] = {
    "print","len","range","type","int","float","str","list","bool",
    "sum","avg","min","max","dot","mmul","abs","band","bor","bxor","bnot","shl","shr",
    "sqrt","floor","ceil","exp","log","sin","cos","tan",
    "bin","asof_sort","asof_bin","asof_index","asof_index_count",
    "parse_check",
    "sort","reverse","zip","enumerate","map","filter",
    "table","columns","shape","head","tail","sublist","drop","catenate","join","group","group_sum","take",
    "append","pop","keys","values",
    "load","save","input","readline","wait","repr","clock","timer",
    "input_get_hz","input_set_hz","input_get_x","input_get_y","input_get_wheel",
    "input_key_down","input_keys_clear",
    "input_set_x","input_set_y","input_set_wheel","input_get_qwerty","input_set_own_gui","input_qwerty_reload",
    "ipc_accept","ipc_close","ipc_connect","ipc_join","ipc_listen","ipc_poll","ipc_publish",
    "ipc_recv","ipc_recv_bin","ipc_recv_msg","ipc_recv_msg_nowait","ipc_recv_nowait",
    "ipc_recv_nowait_bin","ipc_recv_req","ipc_recv_req_nowait","ipc_rdma_available",
    "ipc_reply","ipc_send","ipc_send_async","ipc_send_n","ipc_send_sync","ipc_set_nonblock",
    "ipc_shm_attach","ipc_shm_broadcast_attach","ipc_shm_broadcast_create","ipc_shm_close",
    "ipc_shm_create","ipc_shm_open","ipc_shm_view",
    "graph_create","graph_add","graph_query","graph_neighbors","graph_path",
    "graph_from_table","graph_to_table","graph_count","graph_clear",
    "rest_request","rest_get","rest_post","rest_put","rest_delete",
    "rest_listen","rest_listen_tls","rest_accept","rest_read","rest_write","rest_close","rest_set_nonblock",
    "ws_connect","ws_accept","ws_send","ws_send_bin","ws_recv","ws_poll","ws_close","ws_set_nonblock",
    "server_serve",
    "pcm_open","pcm_write","pcm_close",
    "read","write","readlines",
    "listdir","walk","stat",
    "path_join","path_exists","path_isdir","path_isfile",
    "path_basename","path_dirname","path_splitext",
    "getcwd","mkdir","getenv","sh",
    "machine",
    "re_findall","re_sub","re_match","re_split",
    "json_loads","json_dumps","json_load","json_dump",
    "sorted","any","all","isinstance","instanceof","hasattr","getattr",
    "char","chr","ord","hex",
    "dict","ktable","set",
    "next","assert",
    "datetime","format_datetime","date","format_date","time_ms","format_time",
    "save_context","load_context",
    "talk_listen","talk_set_locale","talk_set_model",
    "synth_open","synth_open_audio","synth_close","synth_alive","synth_tick","synth_set_steps","synth_steps","synth_step_pos","synth_spectrum",
    "synth_set_metro","synth_metro_on","synth_set_metro_sound","synth_metro_sound",
    "synth_set_mute","synth_mute_on",
    "synth_note_on","synth_note_off","synth_set_bpm","synth_bpm",
    "synth_set_tuning","synth_tuning",
    "synth_set_level","synth_level","synth_set_cutoff","synth_cutoff",
    "synth_set_reso","synth_reso",
    "synth_set_attack","synth_attack","synth_set_decay","synth_decay",
    "synth_set_sustain","synth_sustain","synth_set_release","synth_release",
    "synth_set_reverb","synth_reverb","synth_set_pitch_bend","synth_pitch_bend",
    "synth_set_mod","synth_mod",
    "synth_set_seq_row","synth_play","synth_playing",
    "synth_mouse_press","synth_mouse_release","synth_set_viz","synth_viz_mode","synth_set_skin","synth_skin","synth_set_preset","synth_preset","synth_preset_name","synth_vu",
    "synth_load_sample","synth_sample_loaded","synth_sample_name",
    "synth_set_row_note","synth_row_note",
    "synth_looper_rec","synth_looper_play","synth_looper_clear","synth_looper_overdub",
    "synth_looper_rec_on","synth_looper_play_on","synth_looper_has_loop",
    "gfx_open","gfx_close","gfx_alive","gfx_available","gfx_tick","gfx_sync_keys",
    "gfx_clear","gfx_fill_rect","gfx_line","gfx_fill_circle",
    "gfx_click_pending","gfx_click_x","gfx_click_y","gfx_consume_click",
    "gfx_mouse_x","gfx_mouse_y","gfx_mouse_down",
    "gfx_text","gfx_text_width","gfx_copy_rect",
    "sonicpi_bpm","sonicpi_configure","sonicpi_play","sonicpi_send","sonicpi_stop","sonicpi_synth",
    "dsp_ratio_freq","dsp_ratio_cents","dsp_ratio_reduce","dsp_perfect7",
    "dsp_degree_freq","dsp_et_cents","dsp_et_delta",
    "stem_open","stem_close","stem_alive","stem_process","stem_set_gains","stem_gains",
    "stem_latency_ms","stem_mix","stem_separate_file","stem_info",
    "stem_load_ml","stem_unload_ml","stem_ml_info","stem_write_ml_synth",
    "stem_ml_spike","stem_separate_file_ml",
    "stem_si_sdr","stem_read_wav","stem_write_wav",
    "pdf_create","pdf_add_page","pdf_text_at","pdf_save","pdf_open","pdf_page_count","pdf_info","pdf_text","pdf_close",
    "midi_open","midi_close","midi_alive","midi_backend","midi_list","midi_connect","midi_disconnect",
    "midi_note_on","midi_note_off","midi_cc","midi_program","midi_raw","midi_poll",
    "iefs_save","iefs_load","iefs_map","iefs_direct_available",
    "iefs_uring_available","iefs_libaio_available","iefs_dumps","iefs_loads",
    "hdb_open","hdb_close","hdb_create","hdb_write","hdb_parts","hdb_map","hdb_load_part","hdb_load",
    "hdb_scan","hdb_next","hdb_current",
    "hld_encode","hld_decode",
    "compress","decompress",
    "eval",
    "exit",
    NULL
};
static int bi_name_cmp_ptr(const void *a, const void *b) {
    return strcmp(*(const char *const *)a, *(const char *const *)b);
}
int is_builtin(const char *name) {
    static const char **sorted;
    static size_t n;
    if (!name) return 0;
    if (!sorted) {
        size_t i;
        for (i = 0; BUILTINS[i]; i++);
        n = i;
        sorted = malloc(n * sizeof *sorted);
        if (!sorted) {
            for (i = 0; i < n; i++) if (!strcmp(name, BUILTINS[i])) return 1;
            return 0;
        }
        for (i = 0; i < n; i++) sorted[i] = BUILTINS[i];
        qsort(sorted, n, sizeof *sorted, bi_name_cmp_ptr);
    }
    return bsearch(&name, sorted, n, sizeof *sorted, bi_name_cmp_ptr) != NULL;
}

static V *kw_get(V**kwn,V**kwv,int nkw,const char*name){
    i(nkw,{P(kwn[i]->t==T_STR&&!strcmp(kwn[i]->s,name),kwv[i])})return NULL;}
V *shakti_instance_str(V *v, Env *e) {
    if(!shakti_is_instance(v)) return NULL;
    V*f=v_dict_get(v,"__str__");
    if(!f||f->t!=T_FN) return NULL;
    f=v_ref(f);V*r=shakti_call_fn(f,v,NULL,0,NULL,NULL,0,e);v_free(f);
    if(r&&r->t==T_STR) return r;
    v_free(r);
    return NULL;
}
static V *bi_print(V**a,in,V**kwn,V**kwv,int nkw,Env*e){
    V *sep_v=kw_get(kwn,kwv,nkw,"sep");
    V *end_v=kw_get(kwn,kwv,nkw,"end");
    const char *sep=sep_v&&sep_v->t==T_STR?sep_v->s:" ";
    const char *end=end_v&&end_v->t==T_STR?end_v->s:"\n";
    for(int i=0;i<n;i++){
        if(i)printf("%s",sep);
        V*s=shakti_instance_str(a[i],e);
        if(s){fputs(s->s,stdout);v_free(s);}
        else v_print(a[i],0);
    }
    printf("%s",end);fflush(stdout);return v_nil();}
static V *bi_len(V**a,in){
    P(n<1,v_err("len()"))V*v=a[0];
    P(v->t==T_ERR,v_ref(v))
    P(v->t==T_STR,v_int(strlen(v->s)))
    P(is_vec_t(v->t)||v->t==T_LIST||is_mat_t(v->t),v_int(v->n))
    P(v->t==T_DICT||v->t==T_TABLE,v_int(v->n))
    return v_err("no len()");}
static V *bi_range(V**a,in){
    int64_t start=0,stop=0,step=1;
    int ri;
    for(ri=0; ri<n && ri<3; ri++) if(a[ri]->t!=T_INT) return v_err("range: need int");
    if(n==1)stop=a[0]->j;else if(n==2){start=a[0]->j;stop=a[1]->j;}
    else if(n>=3){start=a[0]->j;stop=a[1]->j;step=a[2]->j;}
    P(!step,v_err("step=0"))
    int64_t cnt=0;
    if(step>0&&start<stop){
        int64_t span,adj,num;
        if(__builtin_sub_overflow(stop,start,&span)||__builtin_sub_overflow(step,1,&adj)||
           __builtin_add_overflow(span,adj,&num)) return v_err("range: overflow");
        cnt=num/step;
    } else if(step<0&&start>stop){
        int64_t span,adj,num,nstep;
        if(step==INT64_MIN) return v_err("range: overflow");
        nstep=-step;
        if(__builtin_sub_overflow(start,stop,&span)||__builtin_sub_overflow(nstep,1,&adj)||
           __builtin_add_overflow(span,adj,&num)) return v_err("range: overflow");
        cnt=num/nstep;
    }
    if(cnt<0)cnt=0;
    V*r=v_ivec(cnt);
    if(r->t==T_ERR) return r;
    if(step==1 && cnt>0){
        if(start==0)
            for(int64_t i=0;i<cnt;i++)r->J[i]=i;
        else
            for(int64_t i=0,v=start;i<cnt;i++,v++)r->J[i]=v;
    }else for(int64_t i=0;i<cnt;i++)r->J[i]=start+i*step;
    return r;}
static V *bi_type(V**a,in){
    static V *cache[32];
    int t = n > 0 ? a[0]->t : T_NIL;
    if (t >= 0 && t < 32) {
        if (!cache[t]) cache[t] = v_str(n > 0 ? type_name(a[0]->t) : "NoneType");
        return v_ref(cache[t]);
    }
    return v_str(n > 0 ? type_name(a[0]->t) : "NoneType");
}
/* A number read from a string must use the whole string (surrounding whitespace aside). */
static int str_num_end_ok(const char *s, const char *end) {
    if (end == s) return 0;
    W(isspace((unsigned char)*end),end++)
    return *end == 0;
}
/* Decimal, unless the text has an explicit 0x, 0o, or 0b prefix. A leading 0 is not octal. */
static V *str_to_int(const char *s){
    const char *p=s;
    W(isspace((unsigned char)*p),p++)
    int neg=0;
    if(*p=='+'||*p=='-'){neg=*p=='-';p++;}
    int base=10;
    if(p[0]=='0'&&(p[1]=='x'||p[1]=='X')){base=16;p+=2;}
    else if(p[0]=='0'&&(p[1]=='o'||p[1]=='O')){base=8;p+=2;}
    else if(p[0]=='0'&&(p[1]=='b'||p[1]=='B')){base=2;p+=2;}
    /* strtoull would skip space, take another sign, and in base 16 or 2 another 0x or 0b. */
    if(!p[0]||isspace((unsigned char)*p)||*p=='+'||*p=='-'||
       (base==16&&p[0]=='0'&&(p[1]=='x'||p[1]=='X'))||
       (base==2&&p[0]=='0'&&(p[1]=='b'||p[1]=='B')))
        return v_errf("invalid literal for int(): '%.64s'",s);
    char *end;errno=0;
    unsigned long long mag=strtoull(p,&end,base);
    P(!str_num_end_ok(p,end)||end==p,v_errf("invalid literal for int(): '%.64s'",s))
    if(errno==ERANGE||mag>(unsigned long long)INT64_MAX+(neg?1ULL:0ULL))
        return v_int(neg?INT64_MIN:INT64_MAX);
    if(neg)return v_int(mag==(unsigned long long)INT64_MAX+1ULL?INT64_MIN:-(int64_t)mag);
    return v_int((int64_t)mag);}
static V *str_to_float(const char *s){
    char *end;double x=strtod(s,&end);
    P(!str_num_end_ok(s,end),v_errf("could not convert string to float: '%.64s'",s))
    return v_float(x);}
static V *bi_int(V**a,in){
    P(n<1,v_int(0))V*v=a[0];
    P(v->t==T_INT,v_int(v->j))P(v->t==T_CHAR,v_int(v->j))
    if(v->t==T_FLOAT){ /* truncates toward zero; one no int holds (NaN, an infinity, beyond +-2^63) is refused */
        P(isnan(v->f),v_err("int: NaN is not an int"))P(!(v->f>=-0x1p63&&v->f<0x1p63),v_err("int: float out of int range"))
        return v_int((int64_t)v->f);}
    P(v->t==T_BOOL,v_int(v->j))P(v->t==T_STR,str_to_int(v->s))
    return v_err("cannot convert to int");}
static V *bi_float(V**a,in){
    P(n<1,v_float(0))V*v=a[0];
    P(v->t==T_FLOAT,v_float(v->f))P(v->t==T_INT,v_float((double)v->j))P(v->t==T_CHAR,v_float((double)v->j))
    P(v->t==T_BOOL,v_float(v->j))P(v->t==T_STR,str_to_float(v->s))
    return v_err("cannot convert to float");}
static V *bi_str(V**a,in,Env*e){
    P(n<1,v_str(""))
    P(a[0]->t==T_STR,v_str(a[0]->s))
    {V*r=shakti_instance_str(a[0],e);if(r)return r;}
    char *s=v_to_str(a[0]);V*r=v_str(s);free(s);return r;}
static V *bi_list(V**a,in){
    P(n<1,v_list(0))V*v=a[0];
    if(v->t==T_CHAR){V*r=v_list(1);r->L[0]=v_char((unsigned char)v->j);return r;}
    if(v->t==T_CVEC){V*r=v_cvec(v->n);if(v->n)memcpy(r->B,v->B,(size_t)v->n);return r;}
    if(v->t==T_BVEC){V*r=v_bvec(v->n);if(v->n)memcpy(r->B,v->B,(size_t)v->n);return r;}
    if(v->t==T_IVEC){V*r=v_ivec(v->n);if(v->n)memcpy(r->J,v->J,(size_t)v->n*8);return r;}
    if(v->t==T_FVEC){V*r=v_fvec(v->n);if(v->n)memcpy(r->F,v->F,(size_t)v->n*8);return r;}
    P(v->t==T_LIST,v_copy(v))
    if(v->t==T_STR){int64_t sl=strlen(v->s);V*r=v_list(sl);for(int64_t i=0;i<sl;i++){char b[2]={v->s[i],0};r->L[i]=v_str(b);}return r;}
    if(v->t==T_DICT){V*r=v_copy(v->keys);return r;}
    if(is_mat_t(v->t)){
        V*r=v_list(v->n);
        for(int64_t i=0;i<v->n;i++) r->L[i]=v_mat_row(v,i);
        return r;
    }
    if(v->t==T_TABLE){
        V*r=v_list(v->n);
        for(int64_t i=0;i<v->n;i++) r->L[i]=table_row(v,i);
        return r;
    }
    if(v->t==T_DATE||v->t==T_DATETIME||v->t==T_TIME){
        V*r=v_list(1);r->L[0]=v_copy(v);return r;
    }
    if(v->t==T_ERR) return v_ref(v);
    if(v->t==T_SUBPROCESS||v->t==T_INPUT||v->t==T_FN)
        return v_err("cannot convert to list");
    return v_err("cannot convert to list");}
static V *bi_bool(V**a,in){
    P(n<1,v_bool(0))return v_bool(is_truthy(a[0]));}   /* the truth `if` uses */
static int bi_numvec(V *v) { return v->t == T_IVEC || v->t == T_FVEC || v->t == T_IMAT || v->t == T_FMAT; }
static int64_t mat_nelem(V *v) { return v->n * mat_cols(v); }
/* An exact int total: an int if it fits, else a float, as scalar + promotes on overflow. */
static V *i128_value(__int128 t) {
    if (t >= INT64_MIN && t <= INT64_MAX) return v_int((int64_t)t);
    return v_float((double)t);
}
/* Exact int64 sum; promotes to float on overflow like scalar +. Split halves keep the loop vectorizable. */
static V *i64_sum_value(const int64_t *p, int64_t n) {
    __int128 t = 0;
    for (int64_t off = 0; off < n; off += (int64_t)1 << 31) {
        int64_t m = n - off < ((int64_t)1 << 31) ? n - off : ((int64_t)1 << 31);
        int64_t hi = 0;
        uint64_t lo = 0;
        for (int64_t i = 0; i < m; i++) {
            hi += p[off + i] >> 32;
            lo += (uint32_t)p[off + i];
        }
        t += (__int128)hi * ((int64_t)1 << 32) + (__int128)lo;
    }
    return i128_value(t);
}
/* A running sum of items in order: exact in t while every item so far is an int (a char counts as
 * its code, a bool as 0 or 1), as a list[int] sums (an int if the total fits, else a float), not as
 * + folds them, which turns to float at the first overflow on the way; a float in f from the first
 * float item on (fl). */
typedef struct { __int128 t; double f; int fl; } SumAcc;
static void sum_add_int(SumAcc *s, int64_t j) {
    if (s->fl) s->f += (double)j;
    else s->t += j;
}
static void sum_add_float(SumAcc *s, double x) {
    if (!s->fl) { s->f = (double)s->t; s->fl = 1; }
    s->f += x;
}
static V *sum_acc_value(const SumAcc *s) { return s->fl ? v_float(s->f) : i128_value(s->t); }
static V *vec_reduce_sum(V *v) {
    if (v->t == T_IMAT)
        return i64_sum_value(v->J, mat_nelem(v));
    if (v->t == T_FMAT) {
        int64_t ne = mat_nelem(v);
        return v_float(shakti_sum_f64(v->F, ne));
    }
    if (v->t == T_IVEC)
        return i64_sum_value(v->J, v->n);
    if (v->t == T_FVEC)
        return v_float(shakti_sum_f64(v->F, v->n));
    if (v->t == T_CVEC || v->t == T_CMAT) {
        /* the sum of the codes, as a char in arithmetic is its code */
        int64_t s = 0;
        int64_t ne = v->t == T_CMAT ? mat_nelem(v) : v->n;
        for (int64_t i = 0; i < ne; i++) s += v->B[i];
        return v_int(s);
    }
    if (v->t == T_BVEC || v->t == T_BMAT) {
        /* the count of Trues: a bool counts as 0 or 1, as in Python */
        int64_t s = 0;
        int64_t ne = v->t == T_BMAT ? mat_nelem(v) : v->n;
        for (int64_t i = 0; i < ne; i++) s += v->B[i] != 0;
        return v_int(s);
    }
    if (v->t == T_LIST) {
        /* the items up to the first that isn't an int, bool or char go straight into t (an all-int
         * list stays in this loop); the rest are added as sum(a, b, ...) adds its arguments */
        SumAcc s = {0};
        int64_t i = 0;
        for (; i < v->n; i++) {
            V *e = v->L[i];
            if (e->t == T_INT || e->t == T_CHAR) s.t += e->j;
            else if (e->t == T_BOOL) s.t += e->j != 0;
            else break;
        }
        for (; i < v->n; i++) {
            V *e = v->L[i];
            if (e->t == T_INT || e->t == T_CHAR) sum_add_int(&s, e->j);
            else if (e->t == T_BOOL) sum_add_int(&s, e->j != 0);
            else if (e->t == T_FLOAT) sum_add_float(&s, e->f);
            else if (e->t == T_ERR) return v_ref(e);
            else return v_err("sum: bad list element");
        }
        return sum_acc_value(&s);
    }
    return v_err("sum: need vector");
}
static V *vec_reduce_avg(V *v) {
    V *s = vec_reduce_sum(v);
    if (s->t == T_ERR) return s;
    int64_t cnt = v->t >= T_IMAT && v->t <= T_BMAT ? mat_nelem(v) : v->n;
    if (cnt == 0) { v_free(s); return v_float(NAN); }   /* mean of nothing */
    V *r;
    if (s->t == T_INT) r = v_float((double)s->j / (double)cnt);
    else r = v_float(s->f / (double)cnt);
    v_free(s);
    return r;
}
/* min or max of several values (the arguments, or the items of a generic list) compares them with <
 * (min) or > (max), as in Python, and gives the first extreme one itself (max(3, 9, 4) is 9); values
 * that don't compare (an int and a str, a vector, or a None among them) are an error, and an error
 * value passes through. */
static V *bi_extreme(const char *fn, V **a, int64_t n, int op) {
    V *m = a[0];
    if (m->t == T_ERR) return v_ref(m);
    for (int64_t i = 1; i < n; i++) {
        if (a[i]->t == T_ERR) return v_ref(a[i]);
        if ((a[i]->t == T_FLOAT && isnan(a[i]->f)) || (m->t == T_FLOAT && isnan(m->f))) {
            return v_float(NAN);
        }
        V *c = vec_cmp(a[i], m, op);
        /* None compares False either way, so it would win or lose by its place: refuse it */
        int win = c->t == T_BOOL && c->j, ok = c->t == T_BOOL && m->t != T_NIL && a[i]->t != T_NIL;
        v_free(c);
        if (!ok) return v_errf("%s: cannot compare %s and %s", fn, type_name(m->t), type_name(a[i]->t));
        if (win) m = a[i];
    }
    return v_ref(m);
}
static V *vec_reduce_min(V *v) {
    if (v->t == T_IMAT) {
        P(v->n == 0 || mat_cols(v) == 0,v_nil())
        int64_t m = v->J[0];
        int64_t ne = mat_nelem(v);
        for (int64_t i = 1; i < ne; i++) if (v->J[i] < m) m = v->J[i];
        return v_int(m);
    }
    if (v->t == T_FMAT) {
        P(v->n == 0 || mat_cols(v) == 0,v_nil())
        double m = v->F[0];
        int64_t ne = mat_nelem(v);
        for (int64_t i = 1; i < ne; i++) {
            if (isnan(v->F[i]) || isnan(m)) return v_float(NAN);
            if (v->F[i] < m) m = v->F[i];
        }
        return v_float(m);
    }
    if (v->t == T_IVEC) {
        P(v->n == 0,v_nil())
        if (v->n >= ISL_OMP_VEC_MIN)
            return v_int(shakti_min_i64(v->J, v->n));
        int64_t m = v->J[0];
        for (int64_t i = 1; i < v->n; i++) if (v->J[i] < m) m = v->J[i];
        return v_int(m);
    }
    if (v->t == T_FVEC) {
        P(v->n == 0,v_nil())
        if (v->n >= ISL_OMP_VEC_MIN)
            return v_float(shakti_min_f64(v->F, v->n));
        double m = v->F[0];
        for (int64_t i = 1; i < v->n; i++) {
            if (isnan(v->F[i]) || isnan(m)) return v_float(NAN);
            if (v->F[i] < m) m = v->F[i];
        }
        return v_float(m);
    }
    if (v->t == T_CVEC || v->t == T_CMAT) {
        /* chars order by code: the least char */
        int64_t ne = v->t == T_CMAT ? mat_nelem(v) : v->n;
        P(ne == 0,v_nil())
        unsigned char m = v->B[0];
        for (int64_t i = 1; i < ne; i++) if (v->B[i] < m) m = v->B[i];
        return v_char(m);
    }
    if (v->t == T_BVEC || v->t == T_BMAT) {
        /* False < True: min is whether all are True */
        int64_t ne = v->t == T_BMAT ? mat_nelem(v) : v->n;
        P(ne == 0,v_nil())
        for (int64_t i = 0; i < ne; i++) if (!v->B[i]) return v_bool(0);
        return v_bool(1);
    }
    if (v->t == T_LIST) {
        P(v->n == 0,v_nil())
        return bi_extreme("min", v->L, v->n, OP_LT);
    }
    return v_err("min: need vector");
}
static V *vec_reduce_max(V *v) {
    if (v->t == T_IMAT) {
        P(v->n == 0 || mat_cols(v) == 0,v_nil())
        int64_t m = v->J[0];
        int64_t ne = mat_nelem(v);
        for (int64_t i = 1; i < ne; i++) if (v->J[i] > m) m = v->J[i];
        return v_int(m);
    }
    if (v->t == T_FMAT) {
        P(v->n == 0 || mat_cols(v) == 0,v_nil())
        double m = v->F[0];
        int64_t ne = mat_nelem(v);
        for (int64_t i = 1; i < ne; i++) {
            if (isnan(v->F[i]) || isnan(m)) return v_float(NAN);
            if (v->F[i] > m) m = v->F[i];
        }
        return v_float(m);
    }
    if (v->t == T_IVEC) {
        P(v->n == 0,v_nil())
        if (v->n >= ISL_OMP_VEC_MIN)
            return v_int(shakti_max_i64(v->J, v->n));
        int64_t m = v->J[0];
        for (int64_t i = 1; i < v->n; i++) if (v->J[i] > m) m = v->J[i];
        return v_int(m);
    }
    if (v->t == T_FVEC) {
        P(v->n == 0,v_nil())
        if (v->n >= ISL_OMP_VEC_MIN)
            return v_float(shakti_max_f64(v->F, v->n));
        double m = v->F[0];
        for (int64_t i = 1; i < v->n; i++) {
            if (isnan(v->F[i]) || isnan(m)) return v_float(NAN);
            if (v->F[i] > m) m = v->F[i];
        }
        return v_float(m);
    }
    if (v->t == T_CVEC || v->t == T_CMAT) {
        /* chars order by code: the greatest char */
        int64_t ne = v->t == T_CMAT ? mat_nelem(v) : v->n;
        P(ne == 0,v_nil())
        unsigned char m = v->B[0];
        for (int64_t i = 1; i < ne; i++) if (v->B[i] > m) m = v->B[i];
        return v_char(m);
    }
    if (v->t == T_BVEC || v->t == T_BMAT) {
        /* False < True: max is whether any is True */
        int64_t ne = v->t == T_BMAT ? mat_nelem(v) : v->n;
        P(ne == 0,v_nil())
        for (int64_t i = 0; i < ne; i++) if (v->B[i]) return v_bool(1);
        return v_bool(0);
    }
    if (v->t == T_LIST) {
        P(v->n == 0,v_nil())
        return bi_extreme("max", v->L, v->n, OP_GT);
    }
    return v_err("max: need vector");
}
static V *vec_unary_int(V *v, int64_t (*fn)(int64_t)) {
    if (v->t == T_IMAT) {
        V *r = v_imat(v->n, mat_cols(v));
        int64_t ne = mat_nelem(v);
        for (int64_t i = 0; i < ne; i++) r->J[i] = fn(v->J[i]);
        return r;
    }
    P(v->t != T_IVEC, v_err("need int vector"))
    V *r = v_ivec(v->n);
#ifdef _OPENMP
    if (v->n >= ISL_OMP_VEC_MIN)
        #pragma omp parallel for
        for (int64_t i = 0; i < v->n; i++) r->J[i] = fn(v->J[i]);
    else
#endif
        for (int64_t i = 0; i < v->n; i++) r->J[i] = fn(v->J[i]);
    return r;
}
static V *vec_unary_double(V *v, double (*fn)(double)) {
    if (v->t == T_CMAT) {
        V *r = v_fmat(v->n, mat_cols(v));
        int64_t ne = mat_nelem(v);
        for (int64_t i = 0; i < ne; i++) r->F[i] = fn((double)v->B[i]);
        return r;
    }
    if (v->t == T_CVEC) {
        V *r = v_fvec(v->n);
        for (int64_t i = 0; i < v->n; i++) r->F[i] = fn((double)v->B[i]);
        return r;
    }
    if (v->t == T_IMAT) {
        V *r = v_fmat(v->n, mat_cols(v));
        int64_t ne = mat_nelem(v);
        for (int64_t i = 0; i < ne; i++) r->F[i] = fn((double)v->J[i]);
        return r;
    }
    if (v->t == T_FMAT) {
        V *r = v_fmat(v->n, mat_cols(v));
        int64_t ne = mat_nelem(v);
        for (int64_t i = 0; i < ne; i++) r->F[i] = fn(v->F[i]);
        return r;
    }
    if (v->t == T_IVEC) {
        V *r = v_fvec(v->n);
#ifdef _OPENMP
        if (v->n >= ISL_OMP_VEC_MIN)
            #pragma omp parallel for
            for (int64_t i = 0; i < v->n; i++) r->F[i] = fn((double)v->J[i]);
        else
#endif
            for (int64_t i = 0; i < v->n; i++) r->F[i] = fn((double)v->J[i]);
        return r;
    }
    if (v->t == T_FVEC) {
        V *r = v_fvec(v->n);
#ifdef _OPENMP
        if (v->n >= ISL_OMP_VEC_MIN)
            #pragma omp parallel for
            for (int64_t i = 0; i < v->n; i++) r->F[i] = fn(v->F[i]);
        else
#endif
            for (int64_t i = 0; i < v->n; i++) r->F[i] = fn(v->F[i]);
        return r;
    }
    return v_err("need numeric vector");
}
static int64_t iabs64(int64_t x) { return x < 0 ? (int64_t)(0 - (uint64_t)x) : x; }
static V *bi_sum(V **a, in) {
    P(n < 1,v_int(0))
    if (n == 1) {
        V *v = a[0];
        P(v->t == T_ERR,v_ref(v))
        P(v->t >= T_IVEC && v->t <= T_LIST,vec_reduce_sum(v))
        P(v->t >= T_IMAT && v->t <= T_BMAT,vec_reduce_sum(v))
        P(v->t == T_CHAR,v_int(v->j))
        P(v->t == T_FLOAT,v_float(v->f))
        P(v->t == T_INT,v_int(v->j))
        P(v->t == T_BOOL,v_int(v->j != 0))
        return v_errf("sum: unsupported operand type %s", type_name(v->t));
    }
    SumAcc s = {0};   /* the arguments' sums, added in order */
    for (int i = 0; i < n; i++) {
        if (a[i]->t == T_INT || a[i]->t == T_CHAR) sum_add_int(&s, a[i]->j);
        else if (a[i]->t == T_BOOL) sum_add_int(&s, a[i]->j != 0);
        else if (a[i]->t == T_FLOAT) sum_add_float(&s, a[i]->f);
        else if (a[i]->t == T_IVEC || a[i]->t == T_IMAT) {
            const int64_t *p = a[i]->J;
            int64_t nn = a[i]->t == T_IMAT ? a[i]->n * mat_cols(a[i]) : a[i]->n;
            for (int64_t k = 0; k < nn; k++) sum_add_int(&s, p[k]);
        } else if (a[i]->t == T_BVEC || a[i]->t == T_BMAT) {
            const unsigned char *p = a[i]->B;
            int64_t nn = a[i]->t == T_BMAT ? a[i]->n * mat_cols(a[i]) : a[i]->n;
            for (int64_t k = 0; k < nn; k++) sum_add_int(&s, p[k] ? 1 : 0);
        } else if (a[i]->t == T_FVEC || a[i]->t == T_FMAT) {
            const double *p = a[i]->F;
            int64_t nn = a[i]->t == T_FMAT ? a[i]->n * mat_cols(a[i]) : a[i]->n;
            for (int64_t k = 0; k < nn; k++) sum_add_float(&s, p[k]);
        } else if (a[i]->t == T_CVEC || a[i]->t == T_CMAT) {
            const unsigned char *p = a[i]->B;
            int64_t nn = a[i]->t == T_CMAT ? a[i]->n * mat_cols(a[i]) : a[i]->n;
            for (int64_t k = 0; k < nn; k++) sum_add_int(&s, p[k]);
        } else if (a[i]->t == T_LIST) {
            for (int64_t k = 0; k < a[i]->n; k++) {
                V *e = a[i]->L[k];
                if (!e) continue;
                if (e->t == T_INT || e->t == T_CHAR) sum_add_int(&s, e->j);
                else if (e->t == T_BOOL) sum_add_int(&s, e->j != 0);
                else if (e->t == T_FLOAT) sum_add_float(&s, e->f);
                else {
                    V *p = vec_reduce_sum(e);
                    if (!p) return v_err("sum: bad item");
                    if (p->t == T_ERR) return p;
                    if (p->t == T_FLOAT) sum_add_float(&s, p->f);
                    else if (p->t == T_INT) sum_add_int(&s, p->j);
                    else { v_free(p); return v_err("sum: unsupported item"); }
                    v_free(p);
                }
            }
        } else if (a[i]->t == T_ERR) return v_ref(a[i]);
        else return v_errf("sum: unsupported operand type %s", type_name(a[i]->t));
    }
    return sum_acc_value(&s);
}
static V *bi_dot(V **a, in) {
    P(n < 2, v_err("dot(x, y)"))
    if (a[0]->n != a[1]->n) return v_err("dot: length mismatch");
    if (a[0]->t == T_FVEC && a[1]->t == T_FVEC)
        return v_float(shakti_dot_f64(a[0]->F, a[1]->F, a[0]->n));
    if ((a[0]->t == T_INT || a[0]->t == T_FLOAT) &&
        (a[1]->t == T_INT || a[1]->t == T_FLOAT)) {
        double x = a[0]->t == T_INT ? (double)a[0]->j : a[0]->f;
        double y = a[1]->t == T_INT ? (double)a[1]->j : a[1]->f;
        return v_float(x * y);
    }
    if ((a[0]->t == T_IVEC || a[0]->t == T_FVEC) &&
        (a[1]->t == T_IVEC || a[1]->t == T_FVEC)) {
        int a_f = a[0]->t == T_FVEC, b_f = a[1]->t == T_FVEC;
        return v_float(shakti_dot_numeric(
            a_f ? NULL : a[0]->J, a_f ? a[0]->F : NULL, a_f,
            b_f ? NULL : a[1]->J, b_f ? a[1]->F : NULL, b_f,
            a[0]->n));
    }
    return v_err("dot: need numeric vectors or scalars");
}
static V *bi_mmul(V **a, in) {
    P(n < 2, v_err("mmul(a, b)"))
    return mat_matmul(a[0], a[1]);
}
static V *bi_avg(V **a, in) {
    P(n < 1,v_err("avg(v)"))
    P((a[0]->t >= T_IVEC && a[0]->t <= T_LIST) || (a[0]->t >= T_IMAT && a[0]->t <= T_BMAT),vec_reduce_avg(a[0]))
    P(a[0]->t == T_ERR,v_ref(a[0]))
    return v_errf("avg: unsupported operand type %s", type_name(a[0]->t));
}
/* min or max of one argument: a vector or matrix reduces over its items, and a str over its
 * characters, giving the least (greatest) char by code (None when empty); a scalar that orders (a bool,
 * int, float, char, date, datetime or time) is its own min and max; an error passes through, and
 * anything else is an error. */
static V *minmax_one(const char *fn, V *v, int op) {
    if ((v->t >= T_IVEC && v->t <= T_LIST) || (v->t >= T_IMAT && v->t <= T_BMAT))
        return op == OP_LT ? vec_reduce_min(v) : vec_reduce_max(v);
    if (v->t == T_STR) {
        const unsigned char *s = (const unsigned char *)v->s;
        P(!*s,v_nil())
        unsigned char m = *s;
        for (s++; *s; s++) if (op == OP_LT ? *s < m : *s > m) m = *s;
        return v_char(m);
    }
    if (v->t == T_ERR) return v_ref(v);
    if (v->t == T_BOOL || v->t == T_INT || v->t == T_FLOAT || v->t == T_CHAR ||
        v->t == T_DATE || v->t == T_DATETIME || v->t == T_TIME) return v_ref(v);
    return v_errf("%s: unsupported operand type %s", fn, type_name(v->t));
}
static V *bi_min(V **a, in) {
    P(n < 1,v_err("min(v)"))
    P(n > 1,bi_extreme("min", a, n, OP_LT))
    return minmax_one("min", a[0], OP_LT);
}
static V *bi_max(V **a, in) {
    P(n < 1,v_err("max(v)"))
    P(n > 1,bi_extreme("max", a, n, OP_GT))
    return minmax_one("max", a[0], OP_GT);
}
static V *bi_abs(V **a, in) {
    P(n < 1,v_int(0))
    if (a[0]->t == T_IVEC || a[0]->t == T_IMAT) {
        int64_t ne = a[0]->t == T_IVEC ? a[0]->n : a[0]->n * mat_cols(a[0]);
        int ov = 0;
        for (int64_t i = 0; i < ne; i++) if (a[0]->J[i] == INT64_MIN) ov = 1;
        if (ov) {
            V *r = a[0]->t == T_IVEC ? v_fvec(a[0]->n) : v_fmat(a[0]->n, mat_cols(a[0]));
            for (int64_t i = 0; i < ne; i++)
                r->F[i] = a[0]->J[i] < 0 ? -(double)a[0]->J[i] : (double)a[0]->J[i];
            return r;
        }
        return vec_unary_int(a[0], iabs64);
    }
    P(a[0]->t == T_FVEC || a[0]->t == T_FMAT,vec_unary_double(a[0], fabs))
    V *v = a[0];
    P(v->t == T_INT && v->j == INT64_MIN,v_float(-(double)INT64_MIN))
    P(v->t == T_INT,v_int(v->j < 0 ? -v->j : v->j))
    P(v->t == T_FLOAT,v_float(fabs(v->f)))
    P(v->t == T_CHAR,v_int(v->j < 0 ? -v->j : v->j))
    P(v->t == T_ERR,v_ref(v))
    return v_errf("abs: unsupported operand type %s", type_name(v->t));
}
/* Integer bitwise helpers (logical shifts on uint64 bits). */
static int bi_as_i64(V *v, int64_t *out) {
    if (!v || !out || v->t == T_ERR || v->t == T_NIL) return 0;
    if (v->t == T_INT || v->t == T_CHAR) { *out = v->j; return 1; }
    if (v->t == T_BOOL) { *out = v->j ? 1 : 0; return 1; }
    if (v->t == T_FLOAT) {
        if (!isfinite(v->f) || v->f < (double)INT64_MIN || v->f >= 9223372036854775808.0) return 0;
        *out = (int64_t)v->f;
        return 1;
    }
    return 0;
}
static V *bi_band(V **a, in) {
    int64_t x, y;
    P(n < 2, v_err("band(a, b)"))
    if (!bi_as_i64(a[0], &x) || !bi_as_i64(a[1], &y)) return v_err("band: expected int");
    return v_int(x & y);
}
static V *bi_bor(V **a, in) {
    int64_t x, y;
    P(n < 2, v_err("bor(a, b)"))
    if (!bi_as_i64(a[0], &x) || !bi_as_i64(a[1], &y)) return v_err("bor: expected int");
    return v_int(x | y);
}
static V *bi_bxor(V **a, in) {
    int64_t x, y;
    P(n < 2, v_err("bxor(a, b)"))
    if (!bi_as_i64(a[0], &x) || !bi_as_i64(a[1], &y)) return v_err("bxor: expected int");
    return v_int(x ^ y);
}
static V *bi_bnot(V **a, in) {
    int64_t x;
    P(n < 1, v_err("bnot(a)"))
    if (!bi_as_i64(a[0], &x)) return v_err("bnot: expected int");
    return v_int(~x);
}
static V *bi_shl(V **a, in) {
    int64_t x, s;
    P(n < 2, v_err("shl(a, b)"))
    if (!bi_as_i64(a[0], &x) || !bi_as_i64(a[1], &s)) return v_err("shl: expected int");
    P(s < 0 || s >= 64, v_err("shl: shift out of range"))
    return v_int((int64_t)((uint64_t)x << (unsigned)s));
}
static V *bi_shr(V **a, in) {
    int64_t x, s;
    P(n < 2, v_err("shr(a, b)"))
    if (!bi_as_i64(a[0], &x) || !bi_as_i64(a[1], &s)) return v_err("shr: expected int");
    P(s < 0 || s >= 64, v_err("shr: shift out of range"))
    return v_int((int64_t)((uint64_t)x >> (unsigned)s));
}
/* Math builtins: an int, a float or a char (its code) gives a float; an int, float or char vector
 * or matrix maps item by item; an error operand passes through; anything else is refused. */
static V *bi_math1(const char *name, V *v, double (*fn)(double)) {
    P(bi_numvec(v) || v->t == T_CVEC || v->t == T_CMAT, vec_unary_double(v, fn))
    P(v->t == T_INT || v->t == T_CHAR, v_float(fn((double)v->j)))
    P(v->t == T_FLOAT, v_float(fn(v->f)))
    P(v->t == T_ERR, v_ref(v))
    return v_errf("%s: unsupported operand type %s", name, type_name(v->t));
}
#define V_MAP_FUNC(NAME, FUNC) \
static V *bi_##NAME(V **a, in) { \
    P(n < 1, v_err(#NAME "(x)")) \
    return bi_math1(#NAME, a[0], FUNC); \
}
V_MAP_FUNC(sqrt, sqrt)
V_MAP_FUNC(floor, floor)
V_MAP_FUNC(ceil, ceil)
V_MAP_FUNC(exp, exp)
V_MAP_FUNC(log, log)
V_MAP_FUNC(sin, sin)
V_MAP_FUNC(cos, cos)
V_MAP_FUNC(tan, tan)
#undef V_MAP_FUNC
static int cmp_i64(const void*a,const void*b){int64_t x=*(int64_t*)a,y=*(int64_t*)b;return(x>y)-(x<y);}
static int cmp_f64(const void*a,const void*b){double x=*(double*)a,y=*(double*)b;int xn=x!=x,yn=y!=y;if(xn||yn)return xn-yn;return(x>y)-(x<y);}
static int cmp_u8(const void*a,const void*b){unsigned char x=*(unsigned char*)a,y=*(unsigned char*)b;return(x>y)-(x<y);}
static int cmp_list_v(const void*a,const void*b){
    V*x=*(V**)a,*y=*(V**)b;
    if(!x||!y) return (x!=0)-(y!=0);
    if((x->t==T_INT||x->t==T_FLOAT)&&(y->t==T_INT||y->t==T_FLOAT)){
        double dx=x->t==T_INT?(double)x->j:x->f, dy=y->t==T_INT?(double)y->j:y->f;
        int xn=dx!=dx, yn=dy!=dy;
        if(xn||yn) return xn-yn;
        return (dx>dy)-(dx<dy);
    }
    if(x->t==T_STR&&y->t==T_STR) return strcmp(x->s?x->s:"", y->s?y->s:"");
    return (x->t>y->t)-(x->t<y->t);
}
static int cmp_vptr(const void *a, const void *b);
static V *list_ref_elems(V *src);
static V *sort_by_key(V *v, V *fn, Env *e, const char *who, int allow_cvec);
static V *bi_sort(V**a,in,V**kwn,V**kwv,int nkw,Env*e){
    P(n<1,v_list(0))
    P(n>1,v_err("sort(xs)"))
    V*key=kw_get(kwn,kwv,nkw,"key");
    if(key){
        P(key->t!=T_FN,v_err("sort: key must be a function"))
        return sort_by_key(a[0],key,e,"sort",1);
    }
    V*v=a[0];
    if(v->t==T_IVEC){V*r=v_copy(v);qsort(r->J,r->n,8,cmp_i64);return r;}
    if(v->t==T_FVEC){V*r=v_copy(v);qsort(r->F,r->n,8,cmp_f64);return r;}
    if(v->t==T_CVEC){V*r=v_copy(v);qsort(r->B,r->n,1,cmp_u8);return r;}
    if(v->t==T_LIST){V*r=v_copy(v);if(r->n>1&&r->L)qsort(r->L,(size_t)r->n,sizeof(V*),cmp_list_v);return r;}
    return v_err("sort: unsupported type");}
static V *bi_sorted(V**a,in,V**kwn,V**kwv,int nkw,Env*e){
    P(n<1,v_list(0))
    P(n>1,v_err("sorted(xs)"))
    V*key=kw_get(kwn,kwv,nkw,"key");
    if(key){
        P(key->t!=T_FN,v_err("sorted: key must be a function"))
        return sort_by_key(a[0],key,e,"sorted",0);
    }
    if(a[0]->t==T_IVEC||a[0]->t==T_FVEC){
        V*x=v_copy(a[0]);
        if(x->t==T_IVEC) qsort(x->J,(size_t)x->n,sizeof(int64_t),cmp_i64);
        else qsort(x->F,(size_t)x->n,sizeof(double),cmp_f64);
        return x;
    }
    P(a[0]->t!=T_LIST,v_err("sorted(list)"))
    V*r=v_copy(a[0]);
    if(r->n>1&&r->L) qsort(r->L,(size_t)r->n,sizeof(V*),cmp_vptr);
    return r;
}
/* q-compatible bin(keys, query): last i with keys[i] <= query; -1 below range. */
static V *bi_bin(V**a,in){
    P(n<2,v_err("bin(keys, query)"))
    V *keys=a[0], *q=a[1];
    if((keys->t==T_LIST||keys->t==T_IVEC||keys->t==T_FVEC)&&keys->n==0){
        if(q->t==T_INT||q->t==T_FLOAT) return v_int(-1);
        if(q->t==T_IVEC||q->t==T_FVEC){V*r=v_ivec(q->n);for(int64_t i=0;i<q->n;i++)r->J[i]=-1;return r;}
        return v_err("bin: empty keys need scalar or vector query");
    }
    if(keys->t==T_IVEC){
        if(q->t==T_INT) return v_int(shakti_bin_i64(keys->J,keys->n,q->j));
        if(q->t==T_IVEC){
            V *r=v_ivec(q->n);
            shakti_bin_i64_batch(keys->J,keys->n,q->J,q->n,r->J);
            return r;
        }
        return v_err("bin: int keys need int/ivec query");
    }
    if(keys->t==T_FVEC){
        if(q->t==T_FLOAT) return v_int(shakti_bin_f64(keys->F,keys->n,q->f));
        if(q->t==T_INT) return v_int(shakti_bin_f64(keys->F,keys->n,(double)q->j));
        if(q->t==T_FVEC){
            V *r=v_ivec(q->n);
            shakti_bin_f64_batch(keys->F,keys->n,q->F,q->n,r->J);
            return r;
        }
        return v_err("bin: float keys need float/fvec query");
    }
    return v_err("bin: keys must be ivec or fvec");
}

/* Dyadic `,` / `union` / `outer` table joins and list `union`. */
static int asof_col_named(V *tbl,const char *name){
    if(!tbl||tbl->t!=T_TABLE||!name)return 0;
    for(int64_t i=0;i<tbl->keys->n;i++)
        if(tbl->keys->L[i]->t==T_STR&&!strcmp(tbl->keys->L[i]->s,name))return 1;
    return 0;
}
static int asof_ascending_i64(V *v){
    if(!v||v->t!=T_IVEC)return 0;
    for(int64_t i=1;i<v->n;i++)if(v->J[i]<v->J[i-1])return 0;
    return 1;
}
static V *asof_cell(V *col,int64_t row){
    return col_get(col, row);
}
static V *asof_gather_col(V *col,const int64_t *idx,int64_t n){
    int miss=0;
    for(int64_t i=0;i<n;i++)if(idx[i]<0){miss=1;break;}
    if(!miss&&col->t==T_IVEC){
        V *r=v_ivec(n);for(int64_t i=0;i<n;i++){
            if(idx[i]<0||idx[i]>=col->n){v_free(r);miss=1;break;}
            r->J[i]=col->J[idx[i]];
        }
        if(!miss)return r;
        /* fall through to list path */
    }
    if(!miss&&col->t==T_FVEC){
        V *r=v_fvec(n);for(int64_t i=0;i<n;i++){
            if(idx[i]<0||idx[i]>=col->n){v_free(r);miss=1;break;}
            r->F[i]=col->F[idx[i]];
        }
        if(!miss)return r;
    }
    if(!miss&&col->t==T_BVEC){
        V *r=v_bvec(n);for(int64_t i=0;i<n;i++){
            if(idx[i]<0||idx[i]>=col->n){v_free(r);miss=1;break;}
            r->B[i]=col->B[idx[i]];
        }
        if(!miss)return r;
    }
    V *r=v_list(n);
    for(int64_t i=0;i<n;i++)r->L[i]=asof_cell(col,idx[i]);
    return r;
}
static int keys_has_name(V *keys,int64_t n,const char *s){
    for(int64_t i=0;i<n;i++)
        if(keys->L[i]&&keys->L[i]->t==T_STR&&!strcmp(keys->L[i]->s,s))return 1;
    return 0;
}
/* A payload name already on the left is kept as name_2, name_3, ... */
static V *join_fresh_name(V *keys,int64_t n,const char *s){
    if(!keys_has_name(keys,n,s))return v_str(s);
    char buf[256];
    for(int k=2;k<100000;k++){
        snprintf(buf,sizeof buf,"%s_%d",s,k);
        if(!keys_has_name(keys,n,buf))return v_str(buf);
    }
    return v_str(s);
}
static V *table_asof_join_impl(V *left,V *right){
    V *lt=left->vals->L[0],*rt=right->vals->L[0];
    for(int64_t c=1;c<right->keys->n;c++){
        V *name=right->keys->L[c];
        if(name->t!=T_STR)return v_err("asof: right column name must be string");
    }
    int64_t *idx=malloc((size_t)(left->n?left->n:1)*sizeof(int64_t));
    if(!idx)return v_err(",: allocation failed");
    shakti_bin_i64_batch(rt->J,rt->n,lt->J,left->n,idx);
    int64_t nc=left->keys->n+right->keys->n-1;
    V *keys=v_list(nc),*data=v_list(nc);
    int64_t out=0;
    for(int64_t c=0;c<left->keys->n;c++,out++){
        keys->L[out]=v_ref(left->keys->L[c]);
        data->L[out]=col_copy(left->vals->L[c]);
    }
    for(int64_t c=1;c<right->keys->n;c++,out++){
        V *name=right->keys->L[c];
        keys->L[out]=join_fresh_name(keys,out,name->s);
        data->L[out]=asof_gather_col(right->vals->L[c],idx,left->n);
    }
    free(idx);
    V *r=v_table(keys,data);
    v_free(keys);v_free(data);
    return r;
}

typedef struct { int64_t key, row; } JoinI64Pair;
static int join_i64_pair_cmp(const void *a,const void *b){
    const JoinI64Pair *x=a,*y=b;
    if(x->key<y->key)return -1;
    if(x->key>y->key)return 1;
    if(x->row<y->row)return -1;
    if(x->row>y->row)return 1;
    return 0;
}
static int join_i64_unique(const JoinI64Pair *p,int64_t n){
    for(int64_t i=1;i<n;i++)if(p[i].key==p[i-1].key)return 0;
    return 1;
}
static int64_t join_i64_lower(const JoinI64Pair *p,int64_t n,int64_t key){
    int64_t lo=0,hi=n;
    while(lo<hi){int64_t mid=lo+((hi-lo)>>1);if(p[mid].key<key)lo=mid+1;else hi=mid;}
    return lo;
}
static int64_t join_i64_upper(const JoinI64Pair *p,int64_t n,int64_t key){
    int64_t lo=0,hi=n;
    while(lo<hi){int64_t mid=lo+((hi-lo)>>1);if(p[mid].key<=key)lo=mid+1;else hi=mid;}
    return lo;
}
static int join_keys_match(V *left,V *right,const char **err){
    if(!left||!right||left->t!=T_TABLE||right->t!=T_TABLE){*err="join requires two tables";return 0;}
    if(left->keys->n<1||right->keys->n<1){*err="both tables need a first-column key";return 0;}
    V *lk=left->keys->L[0],*rk=right->keys->L[0];
    if(lk->t!=T_STR||rk->t!=T_STR||strcmp(lk->s,rk->s)){*err="first column names must match";return 0;}
    V *lt=left->vals->L[0],*rt=right->vals->L[0];
    if(lt->t!=rt->t){*err="first column types must match";return 0;}
    if(lt->t!=T_IVEC&&lt->t!=T_FVEC&&lt->t!=T_LIST){*err="join key must be ivec, fvec, or list";return 0;}
    return 1;
}
static int join_cell_is_nil(V *v){return !v||v->t==T_NIL;}
/* Grow join index buffers with overflow + NULL checks. Returns 0 on failure. */
static int join_grow_idx(int64_t **lidx, int64_t **ridx, int64_t *cap, int64_t need) {
    if (need <= *cap) return 1;
    int64_t ncap = *cap > 0 ? *cap : 8;
    while (ncap < need) {
        if (ncap > INT64_MAX / 2) return 0;
        ncap *= 2;
    }
    size_t bytes = 0;
    if (__builtin_mul_overflow((size_t)ncap, sizeof(int64_t), &bytes)) return 0;
    int64_t *nl = realloc(*lidx, bytes);
    if (!nl) return 0;
    /* Commit first buffer before attempting the second so a later failure
     * never leaves *lidx dangling at a block already freed by realloc. */
    *lidx = nl;
    int64_t *nr = realloc(*ridx, bytes);
    if (!nr) return 0;
    *ridx = nr;
    *cap = ncap;
    return 1;
}
/* Safe initial capacity for equi-join index arrays. Returns 0 on overflow.
 * Starts modest (left+right+8) and grows via join_grow_idx; for cross joins
 * also reject if left*right would overflow as a hard output-size guard. */
static int join_init_cap(int64_t left_n, int64_t right_n, int cross, int64_t *cap_out) {
    if (cross) {
        int64_t rn = right_n ? right_n : 1;
        int64_t prod, worst;
        if (__builtin_mul_overflow(left_n, rn, &prod)) return 0;
        if (__builtin_add_overflow(prod, right_n, &worst)) return 0;
        if (__builtin_add_overflow(worst, (int64_t)8, &worst)) return 0;
        (void)worst; /* preflight only; allocate modestly and grow */
    }
    int64_t cap;
    if (__builtin_add_overflow(left_n, right_n, &cap)) return 0;
    if (__builtin_add_overflow(cap, (int64_t)8, &cap)) return 0;
    if (cap < 8) cap = 8;
    *cap_out = cap;
    return 1;
}
static V *union_coalesce_col(V *lcol,V *rcol,const int64_t *lidx,const int64_t *ridx,int64_t nout){
    V *r=v_list(nout);
    for(int64_t i=0;i<nout;i++){
        V *lv=lidx[i]>=0&&lcol?asof_cell(lcol,lidx[i]):v_nil();
        V *rv=ridx[i]>=0&&rcol?asof_cell(rcol,ridx[i]):v_nil();
        if(!join_cell_is_nil(lv)){v_free(rv);r->L[i]=lv;}
        else{v_free(lv);r->L[i]=rv;}
    }
    return r;
}
static V *join_build_from_pairs(V *left,V *right,const int64_t *lidx,const int64_t *ridx,int64_t nout){
    int64_t nc=left->keys->n+right->keys->n-1;
    V *keys=v_list(nc),*data=v_list(nc);
    int64_t out=0;
    int need_key_coalesce=0;
    for(int64_t i=0;i<nout;i++)if(lidx[i]<0){need_key_coalesce=1;break;}
    keys->L[out]=v_ref(left->keys->L[0]);
    data->L[out]=need_key_coalesce
        ? union_coalesce_col(left->vals->L[0],right->vals->L[0],lidx,ridx,nout)
        : asof_gather_col(left->vals->L[0],lidx,nout);
    out++;
    /* Right-only outer rows need None in left payloads; asof_gather_col demotes
     * typed ivec/fvec/bvec → list (same as asof right-side misses). When every
     * lidx is non-negative, typed columns are preserved. */
    for(int64_t c=1;c<left->keys->n;c++,out++){
        keys->L[out]=v_ref(left->keys->L[c]);
        data->L[out]=asof_gather_col(left->vals->L[c],lidx,nout);
    }
    for(int64_t c=1;c<right->keys->n;c++,out++){
        V *name=right->keys->L[c];
        keys->L[out]=name&&name->t==T_STR?join_fresh_name(keys,out,name->s):v_str("col");
        data->L[out]=asof_gather_col(right->vals->L[c],ridx,nout);
    }
    V *r=v_table(keys,data);
    v_free(keys);v_free(data);
    return r;
}
static V *join_equi_i64(V *left,V *right,int mode){
    /* mode: 0=auto (left if unique else inner), 1=first-match left, 2=inner,
     * 3=outer, 4=left (keep misses, expand every match). */
    V *lt=left->vals->L[0],*rt=right->vals->L[0];
    JoinI64Pair *rp=malloc((size_t)(right->n?right->n:1)*sizeof(JoinI64Pair));
    if(!rp)return v_err("join: allocation failed");
    for(int64_t i=0;i<right->n;i++){rp[i].key=rt->J[i];rp[i].row=i;}
    qsort(rp,(size_t)right->n,sizeof(JoinI64Pair),join_i64_pair_cmp);
    int unique=join_i64_unique(rp,right->n);
    int first_only=(mode==1)||(mode==0&&unique);
    int expand=(mode==2)||(mode==3)||(mode==4)||(mode==0&&!unique);
    int miss=(mode==1)||(mode==3)||(mode==4)||(mode==0&&unique);
    int do_outer=(mode==3);

    int64_t cap=0;
    if(!join_init_cap(left->n,right->n,expand,&cap)){
        free(rp);return v_err("join: output too large");
    }
    int64_t *lidx=malloc((size_t)cap*sizeof(int64_t));
    int64_t *ridx=malloc((size_t)cap*sizeof(int64_t));
    int64_t *rmatched=NULL;
    if(do_outer){
        rmatched=calloc((size_t)(right->n?right->n:1),sizeof(int64_t));
        if(!rmatched){free(rp);free(lidx);free(ridx);return v_err("join: allocation failed");}
    }
    if(!lidx||!ridx){free(rp);free(lidx);free(ridx);free(rmatched);return v_err("join: allocation failed");}

    int64_t nout=0;
    for(int64_t i=0;i<left->n;i++){
        int64_t key=lt->J[i];
        int64_t lo=join_i64_lower(rp,right->n,key);
        int64_t hi=join_i64_upper(rp,right->n,key);
        if(lo>=hi){
            if(miss){
                if(!join_grow_idx(&lidx,&ridx,&cap,nout+1)){
                    free(rp);free(lidx);free(ridx);free(rmatched);return v_err("join: allocation failed");
                }
                lidx[nout]=i;ridx[nout]=-1;nout++;
            }
        }else if(first_only){
            if(!join_grow_idx(&lidx,&ridx,&cap,nout+1)){
                free(rp);free(lidx);free(ridx);free(rmatched);return v_err("join: allocation failed");
            }
            lidx[nout]=i;ridx[nout]=rp[lo].row;nout++;
            if(rmatched)rmatched[rp[lo].row]=1;
        }else{
            for(int64_t k=lo;k<hi;k++){
                if(!join_grow_idx(&lidx,&ridx,&cap,nout+1)){
                    free(rp);free(lidx);free(ridx);free(rmatched);return v_err("join: allocation failed");
                }
                lidx[nout]=i;ridx[nout]=rp[k].row;nout++;
                if(rmatched)rmatched[rp[k].row]=1;
            }
        }
    }
    if(do_outer){
        for(int64_t j=0;j<right->n;j++){
            if(rmatched[j])continue;
            if(!join_grow_idx(&lidx,&ridx,&cap,nout+1)){
                free(rp);free(lidx);free(ridx);free(rmatched);return v_err("join: allocation failed");
            }
            lidx[nout]=-1;ridx[nout]=j;nout++;
        }
    }
    V *r=join_build_from_pairs(left,right,lidx,ridx,nout);
    free(rp);free(lidx);free(ridx);free(rmatched);
    return r;
}
static int join_vals_equal(V *a,V *b){
    V *c=vec_cmp(a,b,OP_EQ);
    if(!c||c->t==T_ERR){if(c)v_free(c);return 0;}
    int ok=(c->t==T_BOOL&&c->j)||(c->t==T_INT&&c->j);
    v_free(c);
    return ok;
}
static int64_t join_find_list(V *col,V *needle,int64_t start){
    if(col->t==T_LIST){
        for(int64_t i=start;i<col->n;i++)if(join_vals_equal(col->L[i],needle))return i;
    }else if(col->t==T_FVEC&&needle->t==T_FLOAT){
        for(int64_t i=start;i<col->n;i++)if(col->F[i]==needle->f)return i;
    }else if(col->t==T_FVEC&&needle->t==T_INT){
        for(int64_t i=start;i<col->n;i++)if(col->F[i]==(double)needle->j)return i;
    }
    return -1;
}
static int join_key_unique_generic(V *col){
    if(col->t==T_IVEC){
        JoinI64Pair *p=malloc((size_t)(col->n?col->n:1)*sizeof(JoinI64Pair));
        if(!p)return 0;
        for(int64_t i=0;i<col->n;i++){p[i].key=col->J[i];p[i].row=i;}
        qsort(p,(size_t)col->n,sizeof(JoinI64Pair),join_i64_pair_cmp);
        int u=join_i64_unique(p,col->n);
        free(p);return u;
    }
    for(int64_t i=0;i<col->n;i++){
        V *cell=asof_cell(col,i);
        for(int64_t j=i+1;j<col->n;j++){
            V *other=asof_cell(col,j);
            int eq=join_vals_equal(cell,other);
            v_free(other);
            if(eq){v_free(cell);return 0;}
        }
        v_free(cell);
    }
    return 1;
}
static V *join_equi_generic(V *left,V *right,int mode){
    V *lt=left->vals->L[0],*rt=right->vals->L[0];
    if(lt->t==T_IVEC)return join_equi_i64(left,right,mode);
    int unique=join_key_unique_generic(rt);
    int first_only=(mode==1)||(mode==0&&unique);
    int miss=(mode==1)||(mode==3)||(mode==4)||(mode==0&&unique);
    int do_outer=(mode==3);
    (void)unique;
    int64_t cap=0;
    if(!join_init_cap(left->n,right->n,0,&cap))
        return v_err("join: output too large");
    int64_t *lidx=malloc((size_t)cap*sizeof(int64_t));
    int64_t *ridx=malloc((size_t)cap*sizeof(int64_t));
    int64_t *rmatched=NULL;
    if(do_outer)rmatched=calloc((size_t)(right->n?right->n:1),sizeof(int64_t));
    if(!lidx||!ridx||(do_outer&&!rmatched)){free(lidx);free(ridx);free(rmatched);return v_err("join: allocation failed");}
    int64_t nout=0;
    for(int64_t i=0;i<left->n;i++){
        V *needle=asof_cell(lt,i);
        int found=0;
        int64_t j=0;
        while((j=join_find_list(rt,needle,j))>=0){
            found=1;
            if(first_only){
                if(!join_grow_idx(&lidx,&ridx,&cap,nout+1)){
                    v_free(needle);free(lidx);free(ridx);free(rmatched);return v_err("join: allocation failed");
                }
                lidx[nout]=i;ridx[nout]=j;nout++;
                if(rmatched)rmatched[j]=1;
                break;
            }else{
                if(!join_grow_idx(&lidx,&ridx,&cap,nout+1)){
                    v_free(needle);free(lidx);free(ridx);free(rmatched);return v_err("join: allocation failed");
                }
                lidx[nout]=i;ridx[nout]=j;nout++;
                if(rmatched)rmatched[j]=1;
                j++;
            }
        }
        v_free(needle);
        if(!found&&(miss||do_outer)){
            if(!join_grow_idx(&lidx,&ridx,&cap,nout+1)){
                free(lidx);free(ridx);free(rmatched);return v_err("join: allocation failed");
            }
            lidx[nout]=i;ridx[nout]=-1;nout++;
        }
    }
    if(do_outer){
        for(int64_t j=0;j<right->n;j++){
            if(rmatched[j])continue;
            if(!join_grow_idx(&lidx,&ridx,&cap,nout+1)){
                free(lidx);free(ridx);free(rmatched);return v_err("join: allocation failed");
            }
            lidx[nout]=-1;ridx[nout]=j;nout++;
        }
    }
    V *r=join_build_from_pairs(left,right,lidx,ridx,nout);
    free(lidx);free(ridx);free(rmatched);
    return r;
}
V *table_asof_comma_join(V *left,V *right){
    if(!left||!right||left->t!=T_TABLE||right->t!=T_TABLE)
        return v_err("asof: join requires two tables");
    if(left->keys->n<1||right->keys->n<1)
        return v_err("asof: both tables need a first column");
    V *lk=left->keys->L[0],*rk=right->keys->L[0];
    if(lk->t!=T_STR||rk->t!=T_STR||strcmp(lk->s,rk->s))
        return v_err("asof: first column names must match");
    V *lt=left->vals->L[0],*rt=right->vals->L[0];
    if(lt->t!=T_IVEC||rt->t!=T_IVEC)
        return v_err("asof: first columns must be integer vectors");
    if(!asof_ascending_i64(lt)||!asof_ascending_i64(rt))
        return v_err("asof: both first columns must be sorted ascending");
    return table_asof_join_impl(left,right);
}
V *table_comma_join(V *left,V *right){
    if(!left||!right||left->t!=T_TABLE||right->t!=T_TABLE)
        return v_err(",: join requires two tables");
    const char *err=NULL;
    if(!join_keys_match(left,right,&err))
        return v_errf(",: %s",err?err:"bad join keys");
    return join_equi_generic(left,right,2);
}
static int table_col_index(V *t,const char *name){
    if(!t||t->t!=T_TABLE||!name||!t->keys)return -1;
    for(int64_t i=0;i<t->keys->n;i++)
        if(t->keys->L[i]&&t->keys->L[i]->t==T_STR&&!strcmp(t->keys->L[i]->s,name))return (int)i;
    return -1;
}
/* Key column moved to the front and named key_name. Other columns keep their order. */
static V *table_key_front(V *t,int key_idx,const char *key_name){
    int64_t nc=t->keys->n;
    V *keys=v_list(nc),*data=v_list(nc);
    keys->L[0]=v_str(key_name);
    data->L[0]=v_ref(t->vals->L[key_idx]);
    int64_t o=1;
    for(int64_t c=0;c<nc;c++){
        if(c==key_idx)continue;
        keys->L[o]=v_ref(t->keys->L[c]);
        data->L[o]=v_ref(t->vals->L[c]);
        o++;
    }
    V *r=v_table(keys,data);
    v_free(keys);v_free(data);
    return r;
}
V *table_join_on(V *left,V *right,const char *lkey,const char *rkey,int mode){
    if(!left||!right||left->t!=T_TABLE||right->t!=T_TABLE)
        return v_err("join: requires two tables");
    if(!lkey||!lkey[0])return v_err("join: missing key");
    if(!rkey||!rkey[0])rkey=lkey;
    int li=table_col_index(left,lkey),ri=table_col_index(right,rkey);
    if(li<0)return v_errf("join: unknown column '%s'",lkey);
    if(ri<0)return v_errf("join: unknown column '%s'",rkey);
    V *L=table_key_front(left,li,lkey);
    V *R=table_key_front(right,ri,lkey);
    if(!L||L->t==T_ERR||!R||R->t==T_ERR){
        V *err=L&&L->t==T_ERR?L:(R&&R->t==T_ERR?R:v_err("join: bad table"));
        if(L&&L!=err)v_free(L);
        if(R&&R!=err)v_free(R);
        return err;
    }
    const char *err=NULL;
    if(!join_keys_match(L,R,&err)){
        v_free(L);v_free(R);
        return v_errf("join: %s",err?err:"bad join keys");
    }
    V *r=join_equi_generic(L,R,mode);
    v_free(L);v_free(R);
    return r;
}
V *table_outer_join(V *left,V *right){
    const char *err=NULL;
    if(!join_keys_match(left,right,&err))
        return v_errf("outer: %s",err?err:"bad join keys");
    return join_equi_generic(left,right,3);
}
V *table_union_join(V *left,V *right){
    const char *err=NULL;
    if(!join_keys_match(left,right,&err))
        return v_errf("union: %s",err?err:"bad join keys");
    V *lt=left->vals->L[0],*rt=right->vals->L[0];
    /* Unique key universe: left order, then unmatched right keys. */
    int64_t cap=0;
    if(!join_init_cap(left->n,right->n,0,&cap))
        return v_err("union: output too large");
    int64_t *lidx=malloc((size_t)cap*sizeof(int64_t));
    int64_t *ridx=malloc((size_t)cap*sizeof(int64_t));
    if(!lidx||!ridx){free(lidx);free(ridx);return v_err("union: allocation failed");}
    int64_t nout=0;
    for(int64_t i=0;i<left->n;i++){
        V *needle=asof_cell(lt,i);
        int64_t j=-1;
        if(lt->t==T_IVEC){
            for(int64_t k=0;k<right->n;k++)if(rt->J[k]==lt->J[i]){j=k;break;}
        }else j=join_find_list(rt,needle,0);
        v_free(needle);
        if(!join_grow_idx(&lidx,&ridx,&cap,nout+1)){
            free(lidx);free(ridx);return v_err("union: allocation failed");
        }
        lidx[nout]=i;ridx[nout]=j;nout++;
    }
    for(int64_t j=0;j<right->n;j++){
        V *needle=asof_cell(rt,j);
        int found=0;
        if(lt->t==T_IVEC){
            for(int64_t i=0;i<left->n;i++)if(lt->J[i]==rt->J[j]){found=1;break;}
        }else found=join_find_list(lt,needle,0)>=0;
        v_free(needle);
        if(found)continue;
        if(!join_grow_idx(&lidx,&ridx,&cap,nout+1)){
            free(lidx);free(ridx);return v_err("union: allocation failed");
        }
        lidx[nout]=-1;ridx[nout]=j;nout++;
    }
    /* Column set = left ∪ right; shared names coalesce. */
    int64_t nc=left->keys->n;
    for(int64_t c=1;c<right->keys->n;c++){
        V *name=right->keys->L[c];
        if(name->t!=T_STR){free(lidx);free(ridx);return v_err("union: column name must be string");}
        if(!asof_col_named(left,name->s))nc++;
    }
    V *keys=v_list(nc),*data=v_list(nc);
    int64_t out=0;
    for(int64_t c=0;c<left->keys->n;c++,out++){
        const char *nm=left->keys->L[c]->s;
        keys->L[out]=v_ref(left->keys->L[c]);
        V *rcol=NULL;
        for(int64_t rc=0;rc<right->keys->n;rc++)
            if(right->keys->L[rc]->t==T_STR&&!strcmp(right->keys->L[rc]->s,nm)){rcol=right->vals->L[rc];break;}
        data->L[out]=union_coalesce_col(left->vals->L[c],rcol,lidx,ridx,nout);
    }
    for(int64_t c=1;c<right->keys->n;c++){
        V *name=right->keys->L[c];
        if(asof_col_named(left,name->s))continue;
        keys->L[out]=v_ref(name);
        data->L[out]=union_coalesce_col(NULL,right->vals->L[c],lidx,ridx,nout);
        out++;
    }
    free(lidx);free(ridx);
    V *r=v_table(keys,data);
    v_free(keys);v_free(data);
    return r;
}
static V *list_from_vec(V *v){
    if(v->t==T_LIST)return v_ref(v);
    if(v->t==T_IVEC){V*r=v_list(v->n);for(int64_t i=0;i<v->n;i++)r->L[i]=v_int(v->J[i]);return r;}
    if(v->t==T_FVEC){V*r=v_list(v->n);for(int64_t i=0;i<v->n;i++)r->L[i]=v_float(v->F[i]);return r;}
    return NULL;
}
V *list_union(V *left,V *right){
    V *a=list_from_vec(left),*b=list_from_vec(right);
    if(!a||!b){if(a)v_free(a);if(b)v_free(b);return v_err("union: list operands required");}
    int64_t sum=0;
    int add_ov=__builtin_add_overflow(a->n,b->n,&sum);
    if(add_ov){v_free(a);v_free(b);return v_err("union: list too large");}
    V *r=v_list(sum);
    int64_t n=0;
    for(int64_t i=0;i<a->n;i++){
        int seen=0;
        for(int64_t j=0;j<n;j++)if(join_vals_equal(r->L[j],a->L[i])){seen=1;break;}
        if(!seen)r->L[n++]=v_ref(a->L[i]);
    }
    for(int64_t i=0;i<b->n;i++){
        int seen=0;
        for(int64_t j=0;j<n;j++)if(join_vals_equal(r->L[j],b->L[i])){seen=1;break;}
        if(!seen)r->L[n++]=v_ref(b->L[i]);
    }
    r->n=n;
    v_free(a);v_free(b);
    return r;
}
/* Sort (eq,time) → list [eq_sorted, time_sorted] for asof_bin. */
static V *bi_asof_sort(V**a,in){
    P(n<2||a[0]->t!=T_IVEC||a[1]->t!=T_IVEC,v_err("asof_sort(eq, time)"))
    P(a[0]->n!=a[1]->n,v_err("asof_sort: length mismatch"))
    V *eq=v_ivec(a[0]->n), *tm=v_ivec(a[1]->n);
    shakti_asof_sort_i64(a[0]->J,a[1]->J,a[0]->n,eq->J,tm->J);
    V *r=v_list(2); r->L[0]=eq; r->L[1]=tm; return r;
}
/* Dense grouped-asof index: sorted (eq,time) plus O(1) group boundaries.
 * Intended for dense nonnegative integer keys (max_key <= row count). */
static V *bi_asof_index(V**a,in){
    P(n<2||a[0]->t!=T_IVEC||a[1]->t!=T_IVEC,v_err("asof_index(eq, time)"))
    P(a[0]->n!=a[1]->n,v_err("asof_index: length mismatch"))
    int64_t rows=a[0]->n;
    V *eq=v_ivec(rows), *tm=v_ivec(rows);
    shakti_asof_sort_i64(a[0]->J,a[1]->J,rows,eq->J,tm->J);
    int64_t max_key=-1;
    if(rows>0){
        if(eq->J[0]<0){v_free(eq);v_free(tm);return v_err("asof_index: keys must be nonnegative");}
        max_key=eq->J[rows-1];
        if(max_key>rows){v_free(eq);v_free(tm);return v_err("asof_index: key range is not dense");}
    }
    V *starts=v_ivec(max_key+2);
    int64_t pos=0;
    for(int64_t key=0;key<=max_key+1;key++){
        while(pos<rows&&eq->J[pos]<key) pos++;
        starts->J[key]=pos;
    }
    V *r=v_list(3);r->L[0]=eq;r->L[1]=tm;r->L[2]=starts;return r;
}
/* Coerce list[int] → owned ivec (or NULL on type error). */
static V *as_ivec_arg(V *v, const char *ctx){
    if(v->t==T_IVEC) return v_ref(v);
    if(v->t!=T_LIST) return NULL;
    V *r=v_ivec(v->n);
    for(int64_t i=0;i<v->n;i++){
        if(!v->L[i]||v->L[i]->t!=T_INT){v_free(r);return NULL;}
        r->J[i]=v->L[i]->j;
    }
    (void)ctx;
    return r;
}
/* Dense key-boundary ivec: b[0]==0, monotonic non-decreasing, b[i]<=n, b[last]==n. */
static int ivec_dense_bounds_ok(const int64_t *b,int64_t bn,int64_t n){
    if(!b||bn<1||b[0]!=0||b[bn-1]!=n)return 0;
    for(int64_t i=1;i<bn;i++)
        if(b[i]<b[i-1]||b[i]>n)return 0;
    return 1;
}
/* Grouped asof index: right side sorted by (eq,time). */
static V *bi_asof_bin(V**a,in){
    P(n<4,v_err("asof_bin(eq, time, query_eq, query_time)"))
    P(a[0]->t!=T_IVEC||a[1]->t!=T_IVEC,v_err("asof_bin: eq/time must be ivec"))
    P(a[0]->n!=a[1]->n,v_err("asof_bin: eq/time length mismatch"))
    V *qeq=as_ivec_arg(a[2],"query_eq");
    if(!qeq) return v_err("asof_bin: query_eq must be ivec or list[int]");
    const int64_t *qtm=NULL; int64_t scalar=0; V *qtm_own=NULL;
    if(a[3]->t==T_IVEC){
        if(a[3]->n!=qeq->n){v_free(qeq);return v_err("asof_bin: query length mismatch");}
        qtm=a[3]->J;
    }else if(a[3]->t==T_LIST){
        qtm_own=as_ivec_arg(a[3],"query_time");
        if(!qtm_own){v_free(qeq);return v_err("asof_bin: query_time must be int or ivec/list[int]");}
        if(qtm_own->n!=qeq->n){v_free(qeq);v_free(qtm_own);return v_err("asof_bin: query length mismatch");}
        qtm=qtm_own->J;
    }else if(a[3]->t==T_INT){
        scalar=a[3]->j;
    }else{v_free(qeq);return v_err("asof_bin: query_time must be int or ivec");}
    V *r=v_ivec(qeq->n);
    shakti_asof_bin_i64(a[0]->J,a[1]->J,a[0]->n,qeq->J,qtm,qeq->n,scalar,r->J);
    v_free(qeq); if(qtm_own) v_free(qtm_own);
    return r;
}
/* Count grouped-asof hits using dense boundaries built by asof_index. */
static V *bi_asof_index_count(V**a,in){
    P(n<3||a[0]->t!=T_LIST||a[0]->n<3,v_err("asof_index_count(index, query_eq, query_time)"))
    V *idx=a[0],*eq=idx->L[0],*tm=idx->L[1],*starts=idx->L[2];
    P(!eq||!tm||!starts||eq->t!=T_IVEC||tm->t!=T_IVEC||starts->t!=T_IVEC,
      v_err("asof_index_count: invalid index"))
    P(eq->n!=tm->n||!ivec_dense_bounds_ok(starts->J,starts->n,tm->n),
      v_err("asof_index_count: invalid index"))
    V *qeq=as_ivec_arg(a[1],"query_eq");
    if(!qeq) return v_err("asof_index_count: query_eq must be ivec or list[int]");
    if(a[2]->t!=T_INT){v_free(qeq);return v_err("asof_index_count: query_time must be int");}
    int64_t hits=0,qtm=a[2]->j;
    for(int64_t j=0;j<qeq->n;j++){
        int64_t key=qeq->J[j];
        if(starts->n < 2 || key<0 || key >= starts->n - 1) continue;
        int64_t start=starts->J[key],end=starts->J[key+1];
        if(start<end&&shakti_bin_i64(tm->J+start,end-start,qtm)>=0) hits++;
    }
    v_free(qeq);
    return v_int(hits);
}
static V *bi_reverse(V**a,in){P(n<1,v_list(0))V*v=a[0];
    if(v->t==T_IVEC){V*r=v_ivec(v->n);for(int64_t i=0;i<v->n;i++)r->J[i]=v->J[v->n-1-i];return r;}
    if(v->t==T_FVEC){V*r=v_fvec(v->n);for(int64_t i=0;i<v->n;i++)r->F[i]=v->F[v->n-1-i];return r;}
    if(v->t==T_CVEC){V*r=v_cvec(v->n);for(int64_t i=0;i<v->n;i++)r->B[i]=v->B[v->n-1-i];return r;}
    if(v->t==T_BVEC){V*r=v_bvec(v->n);for(int64_t i=0;i<v->n;i++)r->B[i]=v->B[v->n-1-i];return r;}
    if(v->t==T_LIST){V*r=v_list(v->n);for(int64_t i=0;i<v->n;i++)r->L[i]=v_ref(v->L[v->n-1-i]);return r;}
    if(v->t==T_STR){int64_t sl=strlen(v->s);char*b=malloc(sl+1);if(!b)return v_err("reverse: out of memory");for(int64_t i=0;i<sl;i++)b[i]=v->s[sl-1-i];b[sl]=0;V*r=v_str(b);free(b);return r;}
    if(is_mat_t(v->t)){int64_t c=mat_cols(v);
        V*r=v->t==T_IMAT?v_imat(v->n,c):v->t==T_FMAT?v_fmat(v->n,c):v->t==T_CMAT?v_cmat(v->n,c):v_bmat(v->n,c);
        for(int64_t i=0;i<v->n;i++){int64_t d=mat_idx(r,i,0),o=mat_idx(v,v->n-1-i,0);
            if(v->t==T_IMAT)memcpy(r->J+d,v->J+o,(size_t)c*sizeof(int64_t));
            else if(v->t==T_FMAT)memcpy(r->F+d,v->F+o,(size_t)c*sizeof(double));
            else memcpy(r->B+d,v->B+o,(size_t)c);}
        return r;}
    if(v->t==T_DICT){V*k=v_list(v->n),*w=v_list(v->n);
        for(int64_t i=0;i<v->n;i++){k->L[i]=v_copy(v->keys->L[v->n-1-i]);w->L[i]=v_copy(v->vals->L[v->n-1-i]);}
        return v_dict_own(k,w);}
    return v_copy(v);}
static int64_t seq_n(V *v);
static V *item_at(V *v, int64_t i);
static V *bi_zip(V**a,in){
    P(n<2,v_list(0))int64_t ml=seq_n(a[0]);for(int i=1;i<n;i++)if(seq_n(a[i])<ml)ml=seq_n(a[i]);
    if(n==2&&a[0]->t==T_IVEC&&a[1]->t==T_IVEC){
        V*r=v_list(ml);
        for(int64_t i=0;i<ml;i++){
            V*u=v_ivec(2);
            u->J[0]=a[0]->J[i];
            u->J[1]=a[1]->J[i];
            r->L[i]=u;
        }
        return r;
    }
    V*r=v_list(ml);for(int64_t i=0;i<ml;i++){V*u=v_list(n);
        for(int j=0;j<n;j++){if(a[j]->t==T_IVEC)u->L[j]=v_int(a[j]->J[i]);
            else if(a[j]->t==T_FVEC)u->L[j]=v_float(a[j]->F[i]);
            else if(a[j]->t==T_CVEC)u->L[j]=v_char(a[j]->B[i]);
            else if(a[j]->t==T_BVEC)u->L[j]=v_bool(a[j]->B[i]!=0);
            else if(a[j]->t==T_LIST)u->L[j]=v_ref(a[j]->L[i]);else u->L[j]=item_at(a[j],i);}
        r->L[i]=u;}return r;}
static int is_seq_t(int t) {
    return t==T_STR||t==T_LIST||t==T_IVEC||t==T_FVEC||t==T_CVEC||t==T_BVEC;
}
static int64_t seq_n(V *v) {
    if (!v) return 0;
    if (v->t==T_STR) return v->s ? (int64_t)strlen(v->s) : 0;
    return v->n > 0 ? v->n : 0;   /* a builtin function's n is -1 */
}
static V *seq_elem(V *v, int64_t i) {
    char b[2];
    switch (v->t) {
    case T_IVEC: return v_int(v->J[i]);
    case T_FVEC: return v_float(v->F[i]);
    case T_CVEC: return v_char(v->B[i]);
    case T_BVEC: return v_bool(v->B[i] != 0);
    case T_LIST: return v->L[i] ? v_ref(v->L[i]) : v_nil();
    case T_STR: b[0]=v->s[i]; b[1]=0; return v_str(b);
    default: return v_nil();
    }
}
/* Item i of v as for gives it, for enumerate, map, filter and zip: a matrix's row, a dict's key, a
 * list's or vector's item, a str's one-character str; None for anything else (a table's row). */
static V *item_at(V *v, int64_t i) {
    if (is_mat_t(v->t)) return v_mat_row(v, i);
    if (v->t==T_DICT) return v_ref(v->keys->L[i]);
    return seq_elem(v, i);
}
static int cmp_vals(V *x, V *y) {
    if (!x || !y) return (x != NULL) - (y != NULL);
    if ((x->t == T_INT || x->t == T_FLOAT) && (y->t == T_INT || y->t == T_FLOAT)) {
        double dx = x->t == T_INT ? (double)x->j : x->f;
        double dy = y->t == T_INT ? (double)y->j : y->f;
        int xn = dx != dx, yn = dy != dy;
        if (xn || yn) return xn - yn;
        return (dx > dy) - (dx < dy);
    }
    if (x->t == T_STR && y->t == T_STR) return strcmp(x->s ? x->s : "", y->s ? y->s : "");
    if (x->t != y->t) return (x->t > y->t) - (x->t < y->t);
    {
        char *ra = v_repr(x), *rb = v_repr(y);
        int c = strcmp(ra ? ra : "", rb ? rb : "");
        free(ra);
        free(rb);
        return c;
    }
}
static int cmp_vptr(const void *a, const void *b) {
    return cmp_vals(*(V *const *)a, *(V *const *)b);
}
typedef struct { V *key; int64_t i; } SortKey;
static int cmp_sort_key(const void *a, const void *b) {
    const SortKey *x = a, *y = b;
    int c = cmp_vals(x->key, y->key);
    if (c) return c;
    return (x->i > y->i) - (x->i < y->i);
}
static V *call_sort_key(V *fn, V *item, Env *e) {
    V *rv;
    if (fn->n == -1) rv = builtin_call(fn->s, &item, 1, NULL, NULL, 0, e);
    else rv = shakti_call_fn(fn, NULL, &item, 1, NULL, NULL, 0, e);
    if (g_returning) {
        g_returning = 0;
        v_free(rv);
        rv = g_retval;
        g_retval = NULL;
    }
    if (g_error) {
        V *er = g_error_val ? g_error_val : v_err("sort: key function raised");
        g_error_val = NULL;
        g_error = 0;
        v_free(rv);
        return er;
    }
    return rv ? rv : v_nil();
}
static V *permute_by_idx(V *src, const int64_t *idx, const char *who) {
    int64_t n = src->n, i;
    V *r = v_copy(src);
    if (n <= 1) return r;
    if (r->t == T_LIST) {
        V **tmp = try_calloc((size_t)n, sizeof(V *));
        if (!tmp) { v_free(r); return v_errf("%s: out of memory", who); }
        memcpy(tmp, r->L, (size_t)n * sizeof(V *));
        for (i = 0; i < n; i++) r->L[i] = tmp[idx[i]];
        free(tmp);
        return r;
    }
    if (r->t == T_IVEC) {
        int64_t *tmp = try_calloc((size_t)n, sizeof(int64_t));
        if (!tmp) { v_free(r); return v_errf("%s: out of memory", who); }
        memcpy(tmp, r->J, (size_t)n * sizeof(int64_t));
        for (i = 0; i < n; i++) r->J[i] = tmp[idx[i]];
        free(tmp);
        return r;
    }
    if (r->t == T_FVEC) {
        double *tmp = try_calloc((size_t)n, sizeof(double));
        if (!tmp) { v_free(r); return v_errf("%s: out of memory", who); }
        memcpy(tmp, r->F, (size_t)n * sizeof(double));
        for (i = 0; i < n; i++) r->F[i] = tmp[idx[i]];
        free(tmp);
        return r;
    }
    if (r->t == T_CVEC) {
        unsigned char *tmp = try_calloc((size_t)n, 1);
        if (!tmp) { v_free(r); return v_errf("%s: out of memory", who); }
        memcpy(tmp, r->B, (size_t)n);
        for (i = 0; i < n; i++) r->B[i] = tmp[idx[i]];
        free(tmp);
        return r;
    }
    v_free(r);
    return v_errf("%s: unsupported type", who);
}
/* Builtin abs on an ivec, fvec, or cvec stores one numeric key per item.
 * Order matches cmp_vals: int and float keys compare as doubles, NaN sorts
 * last, and ties keep input order. abs of INT64_MIN is a float that does not
 * fit in int64, so that vector stays on the generic path. NULL with
 * *fallback set means the caller should use that path. */
typedef struct { double k; int64_t i; } AbsKey;
static int cmp_abs_key(const void *a, const void *b) {
    const AbsKey *x = a, *y = b;
    int xn = x->k != x->k, yn = y->k != y->k;
    if (xn || yn) return xn - yn;
    int c = (x->k > y->k) - (x->k < y->k);
    if (c) return c;
    return (x->i > y->i) - (x->i < y->i);
}
static V *sort_by_abs_num(V *v, const char *who, int *fallback) {
    int64_t n = v->n, i;
    AbsKey *keys;
    int64_t *idx;
    V *r;
    *fallback = 0;
    keys = try_calloc((size_t)n, sizeof *keys);
    if (!keys) return v_errf("%s: out of memory", who);
    if (v->t == T_IVEC) {
        for (i = 0; i < n; i++) {
            int64_t j = v->J[i];
            if (j == INT64_MIN) { free(keys); *fallback = 1; return NULL; }
            keys[i].k = (double)(j < 0 ? -j : j);
            keys[i].i = i;
        }
    } else if (v->t == T_FVEC) {
        for (i = 0; i < n; i++) {
            keys[i].k = fabs(v->F[i]);
            keys[i].i = i;
        }
    } else {
        for (i = 0; i < n; i++) {
            keys[i].k = (double)v->B[i];
            keys[i].i = i;
        }
    }
    if (n > 1) qsort(keys, (size_t)n, sizeof *keys, cmp_abs_key);
    idx = try_calloc((size_t)n, sizeof *idx);
    if (!idx) { free(keys); return v_errf("%s: out of memory", who); }
    for (i = 0; i < n; i++) idx[i] = keys[i].i;
    free(keys);
    r = permute_by_idx(v, idx, who);
    free(idx);
    return r;
}
static V *sort_by_key(V *v, V *fn, Env *e, const char *who, int allow_cvec) {
    int64_t n, i, got;
    SortKey *ord;
    V *r, *item, *err;
    if (!(v->t == T_IVEC || v->t == T_FVEC || v->t == T_LIST || (allow_cvec && v->t == T_CVEC)))
        return v_err(allow_cvec ? "sort: unsupported type" : "sorted(list)");
    n = v->n < 0 ? 0 : v->n;
    if (n == 0) return v_copy(v);
    if (fn->n == -1 && fn->s && !strcmp(fn->s, "abs") &&
        (v->t == T_IVEC || v->t == T_FVEC || v->t == T_CVEC)) {
        int fallback = 0;
        V *fast = sort_by_abs_num(v, who, &fallback);
        if (!fallback) return fast;
    }
    ord = try_calloc((size_t)n, sizeof *ord);
    if (!ord) return v_errf("%s: out of memory", who);
    v = v->t == T_LIST ? list_ref_elems(v) : v_copy(v);   /* fn can change the list being sorted */
    for (i = 0, got = 0; i < n; i++) {
        item = item_at(v, i);
        ord[i].key = call_sort_key(fn, item, e);
        ord[i].i = i;
        v_free(item);
        got = i + 1;
        if (ord[i].key && ord[i].key->t == T_ERR) {
            err = ord[i].key;
            ord[i].key = NULL;
            for (i = 0; i < got; i++) v_free(ord[i].key);
            free(ord);
            v_free(v);
            return err;
        }
    }
    if (n > 1) qsort(ord, (size_t)n, sizeof *ord, cmp_sort_key);
    {
        int64_t *idx = try_calloc((size_t)n, sizeof *idx);
        if (!idx) {
            for (i = 0; i < n; i++) v_free(ord[i].key);
            free(ord);
            v_free(v);
            return v_errf("%s: out of memory", who);
        }
        for (i = 0; i < n; i++) idx[i] = ord[i].i;
        r = permute_by_idx(v, idx, who);
        free(idx);
    }
    v_free(v);
    for (i = 0; i < n; i++) v_free(ord[i].key);
    free(ord);
    return r;
}
static V *bi_enumerate(V**a,in){
    P(n<1,v_list(0))V*v=a[0];int64_t cnt=seq_n(v);
    V*r=v_list(cnt);
    if(v->t==T_IVEC){
        for(int64_t i=0;i<cnt;i++){
            V*u=v_ivec(2);
            u->J[0]=i;
            u->J[1]=v->J[i];
            r->L[i]=u;
        }
        return r;
    }
    for(int64_t i=0;i<cnt;i++){
        V*u=v_list(2);
        u->L[0]=v_int(i);
        u->L[1]=item_at(v,i);
        v_specialize(u);
        r->L[i]=u;
    }
    return r;
}
static V *bi_map(V**a,in,Env*e){
    P(n<2||a[0]->t!=T_FN,v_err("map(fn,iter)"))
    V*fn=a[0],*iter=a[1];int64_t cnt=seq_n(iter);
    V*r=v_list(cnt);
    if(fn->n==-1) {
        for(int64_t i=0;i<cnt;++i){
            if(iter->t!=T_STR&&i>=iter->n){r->n=i;break;}
            V*item=item_at(iter,i);
            V*rv=builtin_call(fn->s,&item,1,NULL,NULL,0,e);
            v_free(item);
            if(g_returning){g_returning=0;v_free(rv);rv=g_retval;g_retval=NULL;}
            if (rv && rv->t == T_ERR) { v_free(r); return rv; }
            r->L[i]=rv;
        }
    } else {
        for(int64_t i=0;i<cnt;i++){
            if(iter->t!=T_STR&&i>=iter->n){r->n=i;break;}
            V*item=item_at(iter,i);
            V*rv=shakti_call_fn(fn,NULL,&item,1,NULL,NULL,0,e);
            v_free(item);
            if(g_returning){g_returning=0;v_free(rv);rv=g_retval;g_retval=NULL;}
            if (rv && rv->t == T_ERR) { v_free(r); return rv; }
            r->L[i]=rv;
        }
    }
    v_specialize(r);   /* list[int] etc., as a comprehension gives */
    return r;
}
static V *bi_filter(V**a,in,Env*e){
    P(n<2||a[0]->t!=T_FN,v_err("filter(fn,iter)"))
    V*fn=a[0],*iter=a[1];int64_t cnt=seq_n(iter);
    V**tmp=calloc(cnt?cnt:1,sizeof(V*));int64_t out=0;
    if(!tmp)return v_err("filter: out of memory");
    if(fn->n==-1) {
        for(int64_t i=0;i<cnt;++i){
            if(iter->t!=T_STR&&i>=iter->n)break;
            V*item=item_at(iter,i);
            V*rv=builtin_call(fn->s,&item,1,NULL,NULL,0,e);
            if(g_returning){g_returning=0;v_free(rv);rv=g_retval;g_retval=NULL;}
            if (rv && rv->t == T_ERR) {
                v_free(item);
                for (int64_t k = 0; k < out; k++) v_free(tmp[k]);
                free(tmp);
                return rv;
            }
            int keep=is_truthy(rv);   /* the truth `if` uses */
            v_free(rv);
            if(keep)tmp[out++]=item;else v_free(item);
        }
    } else {
        for(int64_t i=0;i<cnt;i++){
            if(iter->t!=T_STR&&i>=iter->n)break;
            V*item=item_at(iter,i);
            V*rv=shakti_call_fn(fn,NULL,&item,1,NULL,NULL,0,e);
            if(g_returning){g_returning=0;v_free(rv);rv=g_retval;g_retval=NULL;}
            if (rv && rv->t == T_ERR) {
                v_free(item);
                for (int64_t k = 0; k < out; k++) v_free(tmp[k]);
                free(tmp);
                return rv;
            }
            int keep=is_truthy(rv);   /* the truth `if` uses */
            v_free(rv);if(keep)tmp[out++]=item;else v_free(item);
        }
    }
    V*r=v_list(out);memcpy(r->L,tmp,out*sizeof(V*));free(tmp);
    v_specialize(r);
    return r;
}
static void ivec_grow(V *v) {
    uint32_t cap;
    if (v->n < 0) v->n = 0;
    if (v->_ht_cap > 0 && (uint32_t)v->n < v->_ht_cap) return;
    if (v->_ht_cap > (1u << 30)) shakti_oom("ivec_append");
    cap = v->_ht_cap ? v->_ht_cap * 2 : 8;
    if ((uint32_t)v->n >= cap) {
        if (v->n > (int64_t)UINT32_MAX - 8) shakti_oom("ivec_append");
        cap = (uint32_t)v->n + 8;
    }
    v->J = x_realloc(v->J, (size_t)cap * sizeof(int64_t), "ivec_append");
    v->_ht_cap = cap;
}
/* Items of a list or vector at ix, in that order. A list is left for v_specialize. */
static V *take_col(V *col, const int64_t *ix, int64_t n) {
    int64_t i;
    if (!col) return v_err("take: unsupported type");
    if (col->t == T_IVEC) {
        V *r = v_ivec(n);
        if (!r || r->t == T_ERR) return r ? r : v_err("take: out of memory");
        if (n > 0 && !col->J) { v_free(r); return v_err("take: unsupported type"); }
        for (i = 0; i < n; i++) r->J[i] = col->J[ix[i]];
        return r;
    }
    if (col->t == T_FVEC) {
        V *r = v_fvec(n);
        if (!r || r->t == T_ERR) return r ? r : v_err("take: out of memory");
        if (n > 0 && !col->F) { v_free(r); return v_err("take: unsupported type"); }
        for (i = 0; i < n; i++) r->F[i] = col->F[ix[i]];
        return r;
    }
    if (col->t == T_BVEC) {
        V *r = v_bvec(n);
        if (!r || r->t == T_ERR) return r ? r : v_err("take: out of memory");
        if (n > 0 && !col->B) { v_free(r); return v_err("take: unsupported type"); }
        for (i = 0; i < n; i++) r->B[i] = col->B[ix[i]];
        return r;
    }
    if (col->t == T_CVEC) {
        V *r = v_cvec(n);
        if (!r || r->t == T_ERR) return r ? r : v_err("take: out of memory");
        if (n > 0 && !col->B) { v_free(r); return v_err("take: unsupported type"); }
        for (i = 0; i < n; i++) r->B[i] = col->B[ix[i]];
        return r;
    }
    if (col->t == T_LIST) {
        V *r = v_list(n);
        for (i = 0; i < n; i++) {
            V *e = col->L ? col->L[ix[i]] : NULL;
            r->L[i] = e ? v_ref(e) : v_nil();
        }
        return r;
    }
    if (is_mat_t(col->t)) {
        int64_t cols = mat_cols(col);
        int64_t w = cols > 0 ? cols : 0;
        if (col->t == T_IMAT) {
            V *r = v_imat(n, cols);
            if (!r || r->t == T_ERR) return r ? r : v_err("take: out of memory");
            if (n > 0 && w > 0 && !col->J) { v_free(r); return v_err("take: unsupported type"); }
            for (i = 0; i < n; i++)
                if (w) memcpy(r->J + i * w, col->J + ix[i] * w, (size_t)w * sizeof(int64_t));
            return r;
        }
        if (col->t == T_FMAT) {
            V *r = v_fmat(n, cols);
            if (!r || r->t == T_ERR) return r ? r : v_err("take: out of memory");
            if (n > 0 && w > 0 && !col->F) { v_free(r); return v_err("take: unsupported type"); }
            for (i = 0; i < n; i++)
                if (w) memcpy(r->F + i * w, col->F + ix[i] * w, (size_t)w * sizeof(double));
            return r;
        }
        if (col->t == T_BMAT) {
            V *r = v_bmat(n, cols);
            if (!r || r->t == T_ERR) return r ? r : v_err("take: out of memory");
            if (n > 0 && w > 0 && !col->B) { v_free(r); return v_err("take: unsupported type"); }
            for (i = 0; i < n; i++)
                if (w) memcpy(r->B + i * w, col->B + ix[i] * w, (size_t)w);
            return r;
        }
        {
            V *r = v_cmat(n, cols);
            if (!r || r->t == T_ERR) return r ? r : v_err("take: out of memory");
            if (n > 0 && w > 0 && !col->B) { v_free(r); return v_err("take: unsupported type"); }
            for (i = 0; i < n; i++)
                if (w) memcpy(r->B + i * w, col->B + ix[i] * w, (size_t)w);
            return r;
        }
    }
    return v_err("take: unsupported type");
}
static V *take_gather(V *values, const int64_t *ix, int64_t n) {
    V *r = take_col(values, ix, n);
    if (r && r->t == T_LIST) v_specialize(r);
    return r;
}
static V *take_table(V *tbl, const int64_t *ix, int64_t count) {
    int nc = tbl->keys ? tbl->keys->n : 0;
    int c;
    V *data = v_list(nc);
    V *r;
    for (c = 0; c < nc; c++) {
        V *col = tbl->vals && tbl->vals->L ? tbl->vals->L[c] : NULL;
        V *got = take_col(col, ix, count);
        if (!got || got->t == T_ERR) { v_free(data); return got ? got : v_err("take: out of memory"); }
        data->L[c] = got;
    }
    r = v_table(tbl->keys, data);
    v_free(data);
    return r;
}
/* Positions into a sequence of length nlen. NULL on success; an error value otherwise. */
static V *collect_indices(V *idx, int64_t nlen, int64_t **out, int64_t *count) {
    int64_t n, i, *ix;
    size_t bytes;
    if (idx->t == T_INT || idx->t == T_CHAR) {
        int64_t j = idx->j;
        if (j < 0) j += nlen;
        if (j < 0 || j >= nlen) return v_err("index out of range");
        ix = malloc(sizeof(int64_t));
        if (!ix) return v_err("take: out of memory");
        ix[0] = j;
        *out = ix;
        *count = 1;
        return NULL;
    }
    if (idx->t != T_IVEC && idx->t != T_LIST) return v_err("take: index must be an int");
    n = idx->n > 0 ? idx->n : 0;
    if (n && __builtin_mul_overflow((size_t)n, sizeof(int64_t), &bytes))
        return v_err("take: out of memory");
    ix = n ? malloc(bytes) : NULL;
    if (n && !ix) return v_err("take: out of memory");
    for (i = 0; i < n; i++) {
        int64_t j;
        if (idx->t == T_IVEC) {
            if (!idx->J) { free(ix); return v_err("take: index must be an int"); }
            j = idx->J[i];
        } else {
            V *e = idx->L ? idx->L[i] : NULL;
            if (!e || (e->t != T_INT && e->t != T_CHAR)) {
                free(ix);
                return v_err("take: index must be an int");
            }
            j = e->j;
        }
        if (j < 0) j += nlen;
        if (j < 0 || j >= nlen) { free(ix); return v_err("index out of range"); }
        ix[i] = j;
    }
    *out = ix;
    *count = n;
    return NULL;
}
static V *take_dict_keys(V *d, V *keys) {
    int64_t n = keys->n > 0 ? keys->n : 0, i;
    V *r = v_list(n);
    for (i = 0; i < n; i++) {
        V *k = seq_elem(keys, i);
        V *f = v_dict_find(d, k);
        r->L[i] = f ? v_ref(f) : v_nil();
        v_free(k);
    }
    v_specialize(r);
    return r;
}
static V *take_chain[SHAKTI_CALL_MAX_DEPTH];
static int take_sp;
static int take_on_chain(V *d) {
    int i;
    for (i = 0; i < take_sp; i++) if (take_chain[i] == d) return 1;
    return 0;
}
static V *take_apply(V *values, V *indices) {
    if (!values || !indices) return v_err("take(values, indices)");
    if (indices->t == T_DICT) {
        V *d = v_dict_empty();
        int64_t i;
        int cyclic;
        if (!indices->keys || !indices->vals) { v_free(d); return v_err("take(values, indices)"); }
        cyclic = take_on_chain(indices);
        if (take_sp >= SHAKTI_CALL_MAX_DEPTH || cyclic) {
            v_free(d);
            return v_err(cyclic ? "take: cyclic dict" : "recursion limit exceeded");
        }
        take_chain[take_sp++] = indices;
        for (i = 0; i < indices->n; i++) {
            V *got = take_apply(values, indices->vals->L[i]);
            if (!got || got->t == T_ERR) {
                take_sp--;
                v_free(d);
                return got ? got : v_err("take(values, indices)");
            }
            v_dict_set_key(d, indices->keys->L[i], got);
            v_free(got);
        }
        take_sp--;
        return d;
    }
    if (values->t == T_DICT) {
        if (indices->t == T_LIST || is_vec_t(indices->t)) return take_dict_keys(values, indices);
        {
            V *f = v_dict_find(values, indices);
            return f ? v_ref(f) : v_nil();
        }
    }
    if ((indices->t == T_INT || indices->t == T_CHAR) &&
        (values->t == T_LIST || is_vec_t(values->t))) {
        int64_t nlen = values->n > 0 ? values->n : 0;
        int64_t j = indices->j;
        if (j < 0) j += nlen;
        if (j < 0 || j >= nlen) return v_err("index out of range");
        return seq_elem(values, j);
    }
    if (values->t == T_LIST || is_vec_t(values->t) || values->t == T_TABLE) {
        int64_t nlen = values->n > 0 ? values->n : 0;
        int64_t *ix = NULL, count = 0;
        V *err = collect_indices(indices, nlen, &ix, &count);
        V *r;
        if (err) return err;
        r = values->t == T_TABLE ? take_table(values, ix, count) : take_gather(values, ix, count);
        free(ix);
        return r;
    }
    return v_err("take: unsupported type");
}
static V *bi_take(V **a, int n) {
    P(n != 2 || !a[0] || !a[1], v_err("take(values, indices)"))
    if (a[0]->t == T_ERR) return v_ref(a[0]);
    if (a[1]->t == T_ERR) return v_ref(a[1]);
    return take_apply(a[0], a[1]);
}
static V *bi_group(V **a, int n) {
    V *xs, *d;
    int64_t i, len;
    P(n < 1 || !a[0], v_err("group(values)"))
    xs = a[0];
    if (xs->t == T_ERR) return v_ref(xs);
    if (xs->t != T_LIST && !is_vec_t(xs->t)) return v_err("group: unsupported type");
    len = xs->n > 0 ? xs->n : 0;
    d = v_dict_empty();
    for (i = 0; i < len; i++) {
        V *key = seq_elem(xs, i);
        V *slot = v_dict_find(d, key);
        if (slot) {
            if (slot->t != T_IVEC) { v_free(key); v_free(d); return v_err("group: unsupported type"); }
            ivec_grow(slot);
            slot->J[slot->n++] = i;
        } else {
            V *ix = v_ivec(0);
            if (!ix || ix->t == T_ERR) {
                v_free(key); v_free(d);
                return ix ? ix : v_err("group: out of memory");
            }
            ivec_grow(ix);
            ix->J[ix->n++] = i;
            v_dict_set_key(d, key, ix);
            v_free(ix);
        }
        v_free(key);
    }
    return d;
}
/* J and L share a union, so the old buffer is copied out before the list pointer is stored. */
static void ivec_promote(V *v) {
    int64_t n = v->n > 0 ? v->n : 0;
    int64_t *J = v->J;
    uint32_t cap = 8;
    V **L;
    int64_t i;
    if (n > (int64_t)cap) {
        if (n > (1 << 30)) shakti_oom("ivec_promote");
        cap = (uint32_t)n;
    }
    L = x_calloc((size_t)cap, sizeof(V *), "ivec_promote");
    for (i = 0; i < n; i++)
        L[i] = v_int(J ? J[i] : 0);
    free(J);
    v->t = T_LIST;
    v->L = L;
    v->n = n;
    v->_ht_cap = cap;
    v->bits = 0;
    v->owner_kind = V_OWNER_MALLOC;
    v->map_reg = NULL;
}
/* Mapped payloads are read-only and not malloc-owned; copy them before growing or freeing. */
static int ivec_own(V *v) {
    if (v->owner_kind == V_OWNER_MALLOC) return 0;
    if (v_ensure_writable(v) != 0) return -1;
    v->_ht_cap = v->n > 0 ? (uint32_t)v->n : 0;
    return 0;
}
static void numvec_grow(V *v, size_t el) {
    if (v->n < 0 || v->n >= (int64_t)UINT32_MAX) shakti_oom("vec_append");
    uint32_t n32 = (uint32_t)v->n;
    uint32_t cap = v->_ht_cap;
    if (cap < n32) cap = n32;
    if (n32 < cap) return;
    /* Doubling in uint32_t wraps at 2^31 and then realloc shrinks the buffer. */
    if (cap > (UINT32_MAX / 2u)) shakti_oom("vec_append");
    uint32_t next = cap ? cap * 2u : 8u;
    if (next < n32 + 1u) {
        if (n32 > UINT32_MAX - 8u) shakti_oom("vec_append");
        next = n32 + 8u;
    }
    size_t bytes;
    if (__builtin_mul_overflow((size_t)next, el, &bytes)) shakti_oom("vec_append");
    void *p;
    if (v->t == T_FVEC) { p = x_realloc(v->F, bytes, "vec_append"); v->F = p; }
    else if (v->t == T_IVEC) { p = x_realloc(v->J, bytes, "vec_append"); v->J = p; }
    else { p = x_realloc(v->B, bytes, "vec_append"); v->B = p; }
    v->_ht_cap = next;
}
static V *bi_append(V**a,in){
    if (n >= 1 && a[0] && a[0]->owner_kind == V_OWNER_TABLE)
        return v_err("append: table column");
    if (n >= 2 && a[0] && a[0]->t == T_IVEC) {
        if (ivec_own(a[0]) != 0) return v_err("append: read-only vector");
        if (a[1] && (a[1]->t == T_INT || a[1]->t == T_CHAR)) {
            ivec_grow(a[0]);
            a[0]->J[a[0]->n++] = a[1]->j;
            return v_nil();
        }
        ivec_promote(a[0]);
    }
    if (n >= 2 && a[0] && a[0]->t == T_FVEC && a[1] &&
        (a[1]->t == T_FLOAT || a[1]->t == T_INT || a[1]->t == T_CHAR)) {
        if (ivec_own(a[0]) != 0) return v_err("append: read-only vector");
        numvec_grow(a[0], sizeof(double));
        a[0]->F[a[0]->n++] = a[1]->t == T_FLOAT ? a[1]->f : (double)a[1]->j;
        return v_nil();
    }
    if (n >= 2 && a[0] && a[0]->t == T_BVEC && a[1] && (a[1]->t == T_BOOL || a[1]->t == T_INT)) {
        if (ivec_own(a[0]) != 0) return v_err("append: read-only vector");
        numvec_grow(a[0], 1);
        a[0]->B[a[0]->n++] = a[1]->j ? 1 : 0;
        return v_nil();
    }
    if (n >= 2 && a[0] && a[0]->t == T_CVEC && a[1] && (a[1]->t == T_CHAR || a[1]->t == T_INT)) {
        if (ivec_own(a[0]) != 0) return v_err("append: read-only vector");
        numvec_grow(a[0], 1);
        a[0]->B[a[0]->n++] = (unsigned char)a[1]->j;
        return v_nil();
    }
    P(n<2||!a[0]||a[0]->t!=T_LIST,v_err("append(list,val)"))
    v_list_append(a[0], a[1]); return v_nil();}
static V *bi_pop(V**a,in){
    if (n >= 1 && a[0] && a[0]->owner_kind == V_OWNER_TABLE)
        return v_err("pop: table column");
    if (n >= 1 && a[0] && a[0]->t == T_IVEC) {
        if (a[0]->n <= 0) return v_err("pop");
        return v_int(a[0]->J[--a[0]->n]);
    }
    if (n >= 1 && a[0] && a[0]->t == T_FVEC) {
        if (a[0]->n <= 0) return v_err("pop");
        return v_float(a[0]->F[--a[0]->n]);
    }
    if (n >= 1 && a[0] && a[0]->t == T_BVEC) {
        if (a[0]->n <= 0) return v_err("pop");
        return v_bool(a[0]->B[--a[0]->n] != 0);
    }
    if (n >= 1 && a[0] && a[0]->t == T_CVEC) {
        if (a[0]->n <= 0) return v_err("pop");
        return v_char(a[0]->B[--a[0]->n]);
    }
    P(n<1||!a[0]||a[0]->t!=T_LIST||a[0]->n==0,v_err("pop"))
    V *popped = a[0]->L[--a[0]->n];
    a[0]->L[a[0]->n] = NULL;
    v_specialize(a[0]);
    return popped;}
static V *bi_keys(V**a,in){return n>0&&(a[0]->t==T_DICT||a[0]->t==T_TABLE)?v_copy(a[0]->keys):v_list(0);}
static V *values_copy(V *vals) {
    int64_t i, n;
    int all_int = 1, all_u8 = 1, all_num = 1, all_bool = 1;
    if (!vals || vals->t != T_LIST || vals->n <= 0) {
        V *c = vals ? v_copy(vals) : v_list(0);
        v_specialize(c);
        return c;
    }
    n = vals->n;
    for (i = 0; i < n; i++) {
        V *e = vals->L[i];
        if (!e) return v_copy(vals);
        if (e->t != T_INT && e->t != T_CHAR) all_int = 0;
        if (e->t != T_CHAR) all_u8 = 0;
        if (e->t != T_INT && e->t != T_FLOAT && e->t != T_CHAR) all_num = 0;
        if (e->t != T_BOOL) all_bool = 0;
    }
    if (all_u8) {
        V *c = v_cvec(n);
        for (i = 0; i < n; i++) c->B[i] = (unsigned char)vals->L[i]->j;
        return c;
    }
    if (all_int) {
        V *c = v_ivec(n);
        for (i = 0; i < n; i++) c->J[i] = vals->L[i]->j;
        return c;
    }
    if (all_num) {
        V *c = v_fvec(n);
        for (i = 0; i < n; i++) {
            V *e = vals->L[i];
            c->F[i] = e->t == T_FLOAT ? e->f : (double)e->j;
        }
        return c;
    }
    if (all_bool) {
        V *c = v_bvec(n);
        for (i = 0; i < n; i++) c->B[i] = vals->L[i]->j ? 1 : 0;
        return c;
    }
    {
        V *c = v_copy(vals);
        v_specialize(c);
        return c;
    }
}
static V *bi_values(V**a,in){
    V *c;
    if (!(n>0&&(a[0]->t==T_DICT||a[0]->t==T_TABLE))) return v_list(0);
    c = values_copy(a[0]->vals);
    return c;
}
static V *list_ref_elems(V *src) {
    V *c = v_list(src ? src->n : 0);
    int64_t i;
    if (!src) return c;
    for (i = 0; i < src->n; i++) c->L[i] = src->L[i] ? v_ref(src->L[i]) : v_nil();
    return c;
}
/* table(...): each column a vector, list or matrix (v_table checks they are one length);
 * an error column is the result. */
static V *table_cols(V *k, V *v) {
    for(int64_t i=0;i<v->n;i++){V*c=v->L[i];
        if(c->t==T_ERR)return v_ref(c);
        if(!is_vec_t(c->t)&&c->t!=T_LIST&&!is_mat_t(c->t))
            return v_errf("table column must be a vector, list or matrix, not %s",type_name(c->t));}
    V *data = v_list(v->n);
    for (int64_t i = 0; i < v->n; i++) data->L[i] = col_copy(v->L[i]);
    return v_table_own(v_ref(k), data);
}
static V *bi_table(V**a,in,V**kwn,V**kwv,int nkw){
    if(n==1&&a[0]->t==T_DICT){
        V*k=list_ref_elems(a[0]->keys),*v=list_ref_elems(a[0]->vals);
        V*r=table_cols(k,v);v_free(k);v_free(v);return r;}
    if(nkw>0){V*p=v_list(nkw),*d=v_list(nkw);
        for(int i=0;i<nkw;i++){p->L[i]=v_ref(kwn[i]);d->L[i]=v_ref(kwv[i]);}
        V*r=table_cols(p,d);v_free(p);v_free(d);return r;}
    return v_err("table()");}
static V *bi_columns(V**a,in){return n>0&&a[0]->t==T_TABLE?v_copy(a[0]->keys):v_err("columns()");}
static V *bi_shape(V**a,in){
    P(n<1,v_err("shape()"))
    if (a[0]->t == T_TABLE) {
        V*r=v_list(2);r->L[0]=v_int(a[0]->n);r->L[1]=v_int(a[0]->keys->n);return r;
    }
    P(!is_mat_t(a[0]->t),v_err("shape()"))
    V*r=v_list(2);r->L[0]=v_int(a[0]->n);r->L[1]=v_int(mat_cols(a[0]));return r;}
static V *bi_head(V**a,in){
    P(n<1,v_nil())int64_t cnt=n>=2&&a[1]->t==T_INT?a[1]->j:5;V*v=a[0];
    if(v&&v->t==T_ERR)return v_ref(v);
    if(cnt<0)cnt=0;
    if(v->t==T_IVEC){int64_t m=cnt<v->n?cnt:v->n;V*r=v_ivec(m);memcpy(r->J,v->J,m*8);return r;}
    if(v->t==T_FVEC){int64_t m=cnt<v->n?cnt:v->n;V*r=v_fvec(m);memcpy(r->F,v->F,m*8);return r;}
    if(v->t==T_CVEC){int64_t m=cnt<v->n?cnt:v->n;V*r=v_cvec(m);memcpy(r->B,v->B,(size_t)m);return r;}
    if(v->t==T_BVEC){int64_t m=cnt<v->n?cnt:v->n;V*r=v_bvec(m);memcpy(r->B,v->B,(size_t)m);return r;}
    if(v->t==T_LIST){int64_t m=cnt<v->n?cnt:v->n;V*r=v_list(m);for(int64_t i=0;i<m;i++)r->L[i]=v_ref(v->L[i]);return r;}
    if(v->t==T_TABLE){int64_t m=cnt<v->n?cnt:v->n;int nc=v->keys->n;V*nd=v_list(nc);
        j(nc,{V*col=v->vals->L[j];
            if(col->t==T_IVEC){V*x=v_ivec(m);memcpy(x->J,col->J,m*8);nd->L[j]=x;}
            else if(col->t==T_FVEC){V*x=v_fvec(m);memcpy(x->F,col->F,m*8);nd->L[j]=x;}
            else if(col->t==T_CVEC){V*x=v_cvec(m);memcpy(x->B,col->B,(size_t)m);nd->L[j]=x;}
            else if(col->t==T_BVEC){V*x=v_bvec(m);memcpy(x->B,col->B,(size_t)m);nd->L[j]=x;}
            else if(col->t==T_LIST){V*x=v_list(m);for(int64_t i=0;i<m;i++)x->L[i]=v_ref(col->L[i]);nd->L[j]=x;}
            else if(col->t==T_IMAT){int64_t cols=mat_cols(col);V*x=v_imat(m,cols);if(m)memcpy(x->J,col->J,(size_t)m*cols*8);nd->L[j]=x;}
            else if(col->t==T_FMAT){int64_t cols=mat_cols(col);V*x=v_fmat(m,cols);if(m)memcpy(x->F,col->F,(size_t)m*cols*8);nd->L[j]=x;}
            else if(col->t==T_BMAT){int64_t cols=mat_cols(col);V*x=v_bmat(m,cols);if(m)memcpy(x->B,col->B,(size_t)m*cols);nd->L[j]=x;}
            else if(col->t==T_CMAT){int64_t cols=mat_cols(col);V*x=v_cmat(m,cols);if(m)memcpy(x->B,col->B,(size_t)m*cols);nd->L[j]=x;}
            else nd->L[j]=v_ref(col);})
        V*r=v_table(v->keys,nd);v_free(nd);return r;}
    return v_nil();}
static V *bi_tail(V**a,in){
    P(n<1,v_nil())int64_t cnt=n>=2&&a[1]->t==T_INT?a[1]->j:5;V*v=a[0];
    if(v&&v->t==T_ERR)return v_ref(v);
    if(cnt<0)cnt=0;
    int64_t start=v->n>cnt?v->n-cnt:0,m=v->n-start;
    if(v->t==T_IVEC){V*r=v_ivec(m);memcpy(r->J,v->J+start,m*8);return r;}
    if(v->t==T_FVEC){V*r=v_fvec(m);memcpy(r->F,v->F+start,m*8);return r;}
    if(v->t==T_CVEC){V*r=v_cvec(m);memcpy(r->B,v->B+start,(size_t)m);return r;}
    if(v->t==T_BVEC){V*r=v_bvec(m);memcpy(r->B,v->B+start,(size_t)m);return r;}
    if(v->t==T_LIST){V*r=v_list(m);for(int64_t i=0;i<m;i++)r->L[i]=v_ref(v->L[start+i]);return r;}
    if(v->t==T_TABLE){
        int nc=v->keys->n;V*nd=v_list(nc);
        j(nc,{V*col=v->vals->L[j];
            if(col->t==T_IVEC){V*x=v_ivec(m);memcpy(x->J,col->J+start,m*8);nd->L[j]=x;}
            else if(col->t==T_FVEC){V*x=v_fvec(m);memcpy(x->F,col->F+start,m*8);nd->L[j]=x;}
            else if(col->t==T_CVEC){V*x=v_cvec(m);memcpy(x->B,col->B+start,(size_t)m);nd->L[j]=x;}
            else if(col->t==T_BVEC){V*x=v_bvec(m);memcpy(x->B,col->B+start,(size_t)m);nd->L[j]=x;}
            else if(col->t==T_LIST){V*x=v_list(m);for(int64_t i=0;i<m;i++)x->L[i]=v_ref(col->L[start+i]);nd->L[j]=x;}
            else if(col->t==T_IMAT){int64_t cols=mat_cols(col);V*x=v_imat(m,cols);if(m)memcpy(x->J,col->J+start*cols,(size_t)m*cols*8);nd->L[j]=x;}
            else if(col->t==T_FMAT){int64_t cols=mat_cols(col);V*x=v_fmat(m,cols);if(m)memcpy(x->F,col->F+start*cols,(size_t)m*cols*8);nd->L[j]=x;}
            else if(col->t==T_BMAT){int64_t cols=mat_cols(col);V*x=v_bmat(m,cols);if(m)memcpy(x->B,col->B+start*cols,(size_t)m*cols);nd->L[j]=x;}
            else if(col->t==T_CMAT){int64_t cols=mat_cols(col);V*x=v_cmat(m,cols);if(m)memcpy(x->B,col->B+start*cols,(size_t)m*cols);nd->L[j]=x;}
            else nd->L[j]=v_ref(col);})
        V*r=v_table(v->keys,nd);v_free(nd);return r;}
    return v_nil();}
static V *seq_span(V *v, int64_t start, int64_t count) {
    int64_t n = seq_n(v);
    if (start < 0) start = 0;
    if (start > n) start = n;
    if (count < 0) count = 0;
    if (count > n - start) count = n - start;
    switch (v->t) {
    case T_IVEC: { V *r=v_ivec(count); if(count) memcpy(r->J, v->J+start, (size_t)count*8); return r; }
    case T_FVEC: { V *r=v_fvec(count); if(count) memcpy(r->F, v->F+start, (size_t)count*8); return r; }
    case T_CVEC: { V *r=v_cvec(count); if(count) memcpy(r->B, v->B+start, (size_t)count); return r; }
    case T_BVEC: { V *r=v_bvec(count); if(count) memcpy(r->B, v->B+start, (size_t)count); return r; }
    case T_LIST: {
        V *r=v_list(count);
        for(int64_t i=0;i<count;i++) r->L[i]=v->L[start+i] ? v_ref(v->L[start+i]) : v_nil();
        return r;
    }
    case T_STR: {
        char *s = malloc((size_t)count + 1);
        if (!s) return v_err("out of memory");
        if (count) memcpy(s, v->s + start, (size_t)count);
        s[count] = 0;
        { V *r = v_str(s); free(s); return r; }
    }
    default: return v_err("not a list");
    }
}
static int sublist_bounds(V *spec, int64_t n, int64_t *start, int64_t *count) {
    int64_t i, c;
    if (spec->t==T_INT || spec->t==T_CHAR) {
        int64_t k = spec->j;
        if (k >= 0) { *start = 0; *count = k; }
        else if (k == INT64_MIN) { *start = 0; *count = n; }
        else {
            *count = -k;
            *start = n - *count;
            if (*start < 0) { *count += *start; *start = 0; }
        }
        return 1;
    }
    if (spec->t==T_IVEC && spec->n==2) { i = spec->J[0]; c = spec->J[1]; }
    else if (spec->t==T_LIST && spec->n==2 && spec->L[0] && spec->L[1] &&
             (spec->L[0]->t==T_INT || spec->L[0]->t==T_CHAR) &&
             (spec->L[1]->t==T_INT || spec->L[1]->t==T_CHAR)) {
        i = spec->L[0]->j; c = spec->L[1]->j;
    } else return 0;
    if (i < 0) i += n;
    if (i < 0) { c += i; i = 0; }
    if (c < 0) c = 0;
    *start = i; *count = c;
    return 1;
}
static V *bi_sublist(V**a,in){
    int64_t start, count;
    P(n<2,v_err("sublist(n, xs)"))
    P(!is_seq_t(a[1]->t),v_err("sublist: not a list"))
    P(!sublist_bounds(a[0], seq_n(a[1]), &start, &count),v_err("sublist: n must be int or [start, count]"))
    return seq_span(a[1], start, count);
}
static V *bi_drop(V**a,in){
    int64_t k, nlen, start, count;
    P(n<2,v_err("drop(n, xs)"))
    P(!(a[0]->t==T_INT||a[0]->t==T_CHAR),v_err("drop: n must be int"))
    P(!is_seq_t(a[1]->t),v_err("drop: not a list"))
    k = a[0]->j; nlen = seq_n(a[1]);
    if (k >= 0) { start = k; count = nlen - k; }
    else if (__builtin_add_overflow(nlen, k, &count)) { start = 0; count = 0; }
    else start = 0;
    return seq_span(a[1], start, count);
}
static V *seq_cat_same(V *a, V *b) {
    int64_t na, nb, n;
    if (a->t != b->t || !is_seq_t(a->t)) return NULL;
    na = seq_n(a); nb = seq_n(b);
    if (__builtin_add_overflow(na, nb, &n) || n < 0) return v_err("catenate: too large");
    switch (a->t) {
    case T_IVEC: { V *r=v_ivec(n); if(na)memcpy(r->J,a->J,(size_t)na*8); if(nb)memcpy(r->J+na,b->J,(size_t)nb*8); return r; }
    case T_FVEC: { V *r=v_fvec(n); if(na)memcpy(r->F,a->F,(size_t)na*8); if(nb)memcpy(r->F+na,b->F,(size_t)nb*8); return r; }
    case T_CVEC: { V *r=v_cvec(n); if(na)memcpy(r->B,a->B,(size_t)na); if(nb)memcpy(r->B+na,b->B,(size_t)nb); return r; }
    case T_BVEC: { V *r=v_bvec(n); if(na)memcpy(r->B,a->B,(size_t)na); if(nb)memcpy(r->B+na,b->B,(size_t)nb); return r; }
    case T_LIST: {
        V *r=v_list(n);
        for(int64_t i=0;i<na;i++) r->L[i]=a->L[i] ? v_ref(a->L[i]) : v_nil();
        for(int64_t i=0;i<nb;i++) r->L[na+i]=b->L[i] ? v_ref(b->L[i]) : v_nil();
        return r;
    }
    case T_STR: {
        char *s;
        if ((uint64_t)na > SIZE_MAX - 1 || (uint64_t)nb > SIZE_MAX - 1 - (size_t)na)
            return v_err("catenate: too large");
        s = malloc((size_t)na + (size_t)nb + 1);
        if (!s) return v_err("out of memory");
        if (na) memcpy(s, a->s, (size_t)na);
        if (nb) memcpy(s + na, b->s, (size_t)nb);
        s[na + nb] = 0;
        { V *r = v_str(s); free(s); return r; }
    }
    default: return NULL;
    }
}
/* the rows x adds to matrix m when catenated with it, or -1 when x doesn't fit m */
static int64_t mat_cat_rows(V *m, V *x) {
    int rt = m->t==T_IMAT ? T_IVEC : m->t==T_FMAT ? T_FVEC : m->t==T_BMAT ? T_BVEC : T_CVEC;
    if (x->t == m->t && mat_cols(x) == mat_cols(m)) return x->n;
    if (x->t == rt && x->n == mat_cols(m)) return 1;
    return -1;
}
/* A matrix joins by rows: with a matrix of its kind and width, or a vector of its row kind and
   width (one row), the result is a matrix of that kind; NULL when the two don't fit together. */
static V *mat_cat_same(V *a, V *b) {
    V *m = is_mat_t(a->t) ? a : is_mat_t(b->t) ? b : NULL;
    int64_t ra, rb, rows, nc, es;
    if (!m) return NULL;
    ra = mat_cat_rows(m, a); rb = mat_cat_rows(m, b);
    if (ra < 0 || rb < 0) return NULL;
    if (__builtin_add_overflow(ra, rb, &rows)) return v_err("catenate: too large");
    nc = mat_cols(m);
    es = m->t==T_IMAT || m->t==T_FMAT ? 8 : 1;
    V *r = m->t==T_IMAT ? v_imat(rows, nc) : m->t==T_FMAT ? v_fmat(rows, nc) :
           m->t==T_BMAT ? v_bmat(rows, nc) : v_cmat(rows, nc);
    char *d = es == 8 ? (m->t==T_IMAT ? (char *)r->J : (char *)r->F) : (char *)r->B;
    const char *da = es == 8 ? (m->t==T_IMAT ? (char *)a->J : (char *)a->F) : (char *)a->B;
    const char *db = es == 8 ? (m->t==T_IMAT ? (char *)b->J : (char *)b->F) : (char *)b->B;
    if (ra && nc) memcpy(d, da, (size_t)(ra * nc * es));
    if (rb && nc) memcpy(d + ra * nc * es, db, (size_t)(rb * nc * es));
    return r;
}
/* the items catenate takes from x: a sequence's items, a matrix's rows, or x itself */
static int64_t cat_n(V *x) { return is_seq_t(x->t) ? seq_n(x) : is_mat_t(x->t) ? x->n : 1; }
static V *cat_item(V *x, int64_t i) {
    return is_seq_t(x->t) ? seq_elem(x, i) : is_mat_t(x->t) ? v_mat_row(x, i) : v_ref(x);
}
static V *bi_catenate(V**a,in){
    int64_t na, nb, ntot, k;
    V *r, *same;
    P(n<2,v_err("catenate(x, y)"))
    same = seq_cat_same(a[0], a[1]);
    if (same) return same;
    same = mat_cat_same(a[0], a[1]);
    if (same) return same;
    na = cat_n(a[0]);
    nb = cat_n(a[1]);
    if (__builtin_add_overflow(na, nb, &ntot) || ntot < 0) return v_err("catenate: too large");
    r = v_list(ntot); k = 0;
    for(int64_t i=0;i<na;i++) r->L[k++]=cat_item(a[0], i);
    for(int64_t i=0;i<nb;i++) r->L[k++]=cat_item(a[1], i);
    return r;
}
/* One buffer for every part. A matrix is its rows, in order, as one vector. */
static V *join_oom(V *r) {
    if (!r) return v_err("join: out of memory");
    return r;
}
static V *join_mat(V *m) {
    int64_t rows = m->n > 0 ? m->n : 0, cols = mat_cols(m), n;
    if (cols < 0) cols = 0;
    if (__builtin_mul_overflow(rows, cols, &n) || n < 0) return v_err("join: too large");
    if (m->t == T_IMAT) {
        V *r = join_oom(v_ivec(n));
        if (r->t == T_ERR || !n) return r;
        memcpy(r->J, m->J, (size_t)n * 8);
        return r;
    }
    if (m->t == T_FMAT) {
        V *r = join_oom(v_fvec(n));
        if (r->t == T_ERR || !n) return r;
        memcpy(r->F, m->F, (size_t)n * 8);
        return r;
    }
    if (m->t == T_BMAT) {
        V *r = join_oom(v_bvec(n));
        if (r->t == T_ERR || !n) return r;
        memcpy(r->B, m->B, (size_t)n);
        return r;
    }
    if (m->t == T_CMAT) {
        V *r = join_oom(v_cvec(n));
        if (r->t == T_ERR || !n) return r;
        memcpy(r->B, m->B, (size_t)n);
        return r;
    }
    return v_err("join(parts)");
}
static V *join_strs(V *parts) {
    int64_t total = 0, i;
    char *buf, *w;
    for (i = 0; i < parts->n; i++) {
        V *p = parts->L[i];
        int64_t pn = p->s ? (int64_t)strlen(p->s) : 0;
        if (__builtin_add_overflow(total, pn, &total) || total < 0) return v_err("join: too large");
    }
    if ((uint64_t)total > SIZE_MAX - 1) return v_err("join: too large");
    buf = malloc((size_t)total + 1);
    if (!buf) return v_err("join: out of memory");
    w = buf;
    for (i = 0; i < parts->n; i++) {
        V *p = parts->L[i];
        int64_t pn = p->s ? (int64_t)strlen(p->s) : 0;
        if (pn) { memcpy(w, p->s, (size_t)pn); w += pn; }
    }
    *w = 0;
    return v_str_take(buf);
}
static V *join_vecs(V *parts, int kind) {
    int64_t total = 0, i, k = 0;
    for (i = 0; i < parts->n; i++) {
        int64_t pn = seq_n(parts->L[i]);
        if (__builtin_add_overflow(total, pn, &total) || total < 0) return v_err("join: too large");
    }
    if (kind == T_IVEC) {
        V *r = join_oom(v_ivec(total));
        if (r->t == T_ERR) return r;
        for (i = 0; i < parts->n; i++) {
            V *p = parts->L[i];
            int64_t pn = seq_n(p);
            if (pn) memcpy(r->J + k, p->J, (size_t)pn * 8);
            k += pn;
        }
        return r;
    }
    if (kind == T_FVEC) {
        V *r = join_oom(v_fvec(total));
        if (r->t == T_ERR) return r;
        for (i = 0; i < parts->n; i++) {
            V *p = parts->L[i];
            int64_t pn = seq_n(p);
            if (pn) memcpy(r->F + k, p->F, (size_t)pn * 8);
            k += pn;
        }
        return r;
    }
    if (kind == T_CVEC || kind == T_BVEC) {
        V *r = join_oom(kind == T_CVEC ? v_cvec(total) : v_bvec(total));
        if (r->t == T_ERR) return r;
        for (i = 0; i < parts->n; i++) {
            V *p = parts->L[i];
            int64_t pn = seq_n(p);
            if (pn) memcpy(r->B + k, p->B, (size_t)pn);
            k += pn;
        }
        return r;
    }
    return v_err("join(parts)");
}
static V *join_items(V *parts) {
    int64_t total = 0, i, k = 0;
    V *r;
    for (i = 0; i < parts->n; i++) {
        int64_t pn = seq_n(parts->L[i]);
        if (__builtin_add_overflow(total, pn, &total) || total < 0) return v_err("join: too large");
    }
    r = join_oom(v_list(total));
    if (r->t == T_ERR) return r;
    for (i = 0; i < parts->n; i++) {
        V *p = parts->L[i];
        int64_t pn = seq_n(p), j;
        for (j = 0; j < pn; j++) r->L[k++] = seq_elem(p, j);
    }
    return r;
}
static V *bi_join(V **a, in) {
    V *parts;
    int kind = 0, same = 1;
    int64_t i;
    P(n != 1, v_err("join(parts)"))
    parts = a[0];
    if (!parts || parts->t == T_ERR) return parts && parts->t == T_ERR ? v_ref(parts) : v_err("join(parts)");
    if (is_mat_t(parts->t)) return join_mat(parts);
    P(parts->t != T_LIST, v_err("join(parts)"))
    if (parts->n == 0) return v_list(0);
    if (!parts->L) return v_err("join(parts)");
    for (i = 0; i < parts->n; i++) {
        V *p = parts->L[i];
        if (!p) return v_err("join: not a sequence");
        if (p->t == T_ERR) return v_ref(p);
        if (!is_seq_t(p->t)) return v_err("join: not a sequence");
        if (i == 0) kind = p->t;
        else if (p->t != kind) same = 0;
    }
    if (same && kind == T_STR) return join_strs(parts);
    if (same && kind != T_LIST) return join_vecs(parts, kind);
    return join_items(parts);
}
static V *bi_group_sum(V**a,in){
    if(n<3||a[0]->t!=T_TABLE) {
        char buf[128];
        snprintf(buf, sizeof(buf), "group_sum(table,group_col,sum_col) - got nargs=%d, type0=%s", n, n>0?type_name(a[0]->t):"none");
        return v_err(buf);
    }
    P(a[1]->t!=T_STR||a[2]->t!=T_STR,v_err("group_sum: column names must be strings"))
    V*tbl=a[0],*gc=v_nil(),*sc=v_nil();
    for(int i=0;i<tbl->keys->n;i++){
        if(!strcmp(tbl->keys->L[i]->s,a[1]->s))gc=tbl->vals->L[i];
        if(!strcmp(tbl->keys->L[i]->s,a[2]->s))sc=tbl->vals->L[i];}
    P(gc->t==T_NIL||sc->t==T_NIL,v_err("column not found"))
    if (sc->t != T_IVEC && sc->t != T_FVEC)
        return v_err("group_sum: unsupported column type");
    if (gc->t != T_STR && gc->t != T_IVEC && gc->t != T_FVEC && gc->t != T_LIST)
        return v_err("group_sum: unsupported column type");
    V*k=v_list(0),*v=v_list(0);V*res=v_dict(k,v);v_free(k);v_free(v);
    for(int64_t i=0;i<tbl->n;i++){
        char *gs_owned=NULL;
        const char*gs;
        if(gc->t==T_STR)gs=gc->s;
        else if(gc->t==T_IVEC||gc->t==T_FVEC){
            V*cell=gc->t==T_IVEC?v_int(gc->J[i]):v_float(gc->F[i]);
            gs_owned=v_to_str(cell);v_free(cell);
            gs=gs_owned?gs_owned:"?";
        }else if(gc->t==T_LIST&&i<gc->n&&gc->L[i]){
            if(gc->L[i]->t==T_STR)gs=gc->L[i]->s;
            else{gs_owned=v_to_str(gc->L[i]);gs=gs_owned?gs_owned:"?";}
        }else gs="?";
        if(!gs)gs="?";
        double gv=(sc->t==T_FVEC)?sc->F[i]:(sc->t==T_IVEC?(double)sc->J[i]:0);
        V*cur=v_dict_get(res,gs);
        if(!cur){V*cv=v_float(gv);v_dict_set(res,gs,cv);v_free(cv);}
        else{cur->f+=gv;}
        free(gs_owned);}
    return res;}
static V *bi_input(V **a, in) {
    input_hub_init();
    if (n > 0 && a[0]->t == T_STR)
        return v_input_stream(INPUT_STREAM_LINE, a[0]->s);
    if (n > 0 && a[0]->t == T_INT) {
        int64_t m = a[0]->j;
        if (m == 1) return v_input_stream(INPUT_STREAM_RAW, NULL);
        if (m == 2) return v_input_stream(INPUT_STREAM_KEY, NULL);
        /* a timeout no int holds waits for the first event, as NaN does */
        if (m < INT_MIN || m > INT_MAX) return input_wait_ms(INPUT_WAIT_FOREVER);
        return input_poll_ms((int)m);
    }
    if (n > 0 && a[0]->t == T_FLOAT) {
        /* NaN, or a timeout no int holds, waits for the first event */
        if (!float_fits_int(a[0]->f)) return input_wait_ms(INPUT_WAIT_FOREVER);
        return input_poll_ms((int)a[0]->f);
    }
    return input_readline("");
}
static V *bi_readline(V **a, in) {
    const char *prompt = (n > 0 && a[0]->t == T_STR) ? a[0]->s : "";
    return input_readline(prompt);
}
static V *bi_wait(V **a, in) {
    input_hub_init();
    if (n < 1) return input_wait_ms(0);
    if (a[0]->t == T_INT) {
        if (a[0]->j < 0) return input_wait_ms(INPUT_WAIT_FOREVER);
        return input_wait_ms(a[0]->j);
    }
    if (a[0]->t == T_FLOAT) {
        /* NaN, or a timeout no int holds, waits for the first event, as a negative one does */
        if (!float_fits_int(a[0]->f)) return input_wait_ms(INPUT_WAIT_FOREVER);
        return input_wait_ms((int)a[0]->f);
    }
    return input_wait_ms(0);
}
static V *bi_input_get_hz(V **a, in) { (void)a; (void)n; return v_int(input_get_hz()); }
static V *bi_input_set_hz(V **a, in) {
    P(n < 1 || a[0]->t != T_INT, v_err("input_set_hz(n)"))
    input_set_hz((int)a[0]->j);
    return v_nil();
}
static V *bi_input_get_x(V **a, in) { (void)a; (void)n; return v_float(input_get_x()); }
static V *bi_input_get_y(V **a, in) { (void)a; (void)n; return v_float(input_get_y()); }
static V *bi_input_get_wheel(V **a, in) { (void)a; (void)n; return v_float(input_get_wheel()); }
static V *bi_input_set_x(V **a, in) {
    P(n < 1 || a[0]->t != T_FLOAT, v_err("input_set_x(x)"))
    input_set_x(a[0]->f);
    return v_nil();
}
static V *bi_input_set_y(V **a, in) {
    P(n < 1 || a[0]->t != T_FLOAT, v_err("input_set_y(y)"))
    input_set_y(a[0]->f);
    return v_nil();
}
static V *bi_input_set_wheel(V **a, in) {
    P(n < 1 || a[0]->t != T_FLOAT, v_err("input_set_wheel(w)"))
    input_set_wheel(a[0]->f);
    return v_nil();
}
static V *bi_input_get_qwerty(V **a, in) { (void)a; (void)n; return input_get_qwerty(); }
static V *bi_input_set_own_gui(V **a, in) {
    P(n < 1 || a[0]->t != T_INT, v_err("input_set_own_gui(0|1)"))
    input_set_own_gui((int)a[0]->j);
    return v_nil();
}
static V *bi_input_qwerty_reload(V **a, in) {
    (void)a; (void)n;
    input_qwerty_reload();
    return v_nil();
}
static V *bi_input_key_down(V **a, in) {
    P(n < 1 || a[0]->t != T_INT, v_err("input_key_down(code)"))
    return v_int(input_hub_key_down((int)a[0]->j));
}
static V *bi_input_keys_clear(V **a, in) {
    (void)a; (void)n;
    input_hub_keys_clear();
    return v_nil();
}
static V *bi_repr(V**a,in){P(n<1,v_str("None"))char*r=v_repr(a[0]);V*v=v_str(r);free(r);return v;}
static V *bi_datetime(V **a, in) {
    P(n < 1 || a[0]->t != T_STR,v_err("datetime(str)"))
    int64_t ms;
    P(!shakti_parse_datetime_ms(a[0]->s, &ms),v_err("datetime: not a time as YYYY.MM.DDTHH:MM:SS.mmm"))
    return v_datetime(ms);
}
static V *bi_format_datetime(V **a, in) {
    P(n < 1 || a[0]->t != T_DATETIME,v_err("format_datetime(dt)"))
    char buf[32];
    shakti_format_datetime_ms(a[0]->j, buf, sizeof buf);
    return v_str(buf);
}
static V *bi_date(V **a, in) {
    P(n < 1 || a[0]->t != T_STR,v_err("date(str)"))
    int64_t ms;
    P(!shakti_parse_date_ymd(a[0]->s, &ms),v_err("date: not a day as YYYY-MM-DD"))
    return v_date(ms);
}
static V *bi_format_date(V **a, in) {
    P(n < 1 || a[0]->t != T_DATE,v_err("format_date(date)"))
    char buf[16];
    shakti_format_date_ms(a[0]->j, buf, sizeof buf);
    return v_str(buf);
}
static V *bi_time_ms_builtin(V **a, in) {
    P(n < 1 || a[0]->t != T_INT,v_err("time_ms(ms_since_midnight)"))
    int64_t ms = a[0]->j % 86400000LL;
    if(ms < 0) ms += 86400000LL;
    return v_time(ms);
}
static V *bi_format_time(V **a, in) {
    P(n < 1 || a[0]->t != T_TIME,v_err("format_time(time)"))
    char buf[24];
    shakti_format_time_ms(a[0]->j, buf, sizeof buf);
    return v_str(buf);
}
static V *bi_next(V**a,in){
    if(n>=1 && a[0]->t==T_SUBPROCESS) return subprocess_next(*a,-1.0);
    P(n<1||a[0]->t!=T_LIST||a[0]->n==0,n>1?v_ref(a[1]):v_nil())
    return v_ref(a[0]->L[0]);}
typedef V *(*BiCall)(V **a, in, V **kwn, V **kwv, int nkw, Env *e);
static V *bi_isinstance_class(V **a, in) {
    P(n >= 2 && shakti_is_class(a[1]), v_bool(shakti_isinstance(a[0], a[1])))
    return bi_isinstance(a, n);
}

#define BI0(nm) static MS V *bi_w_##nm(V **a,in,V **k,V **v,int nk,Env *e){(void)k;(void)v;(void)nk;(void)e;return bi_##nm(a,n);}
#define BIKW(nm) static MS V *bi_w_##nm(V **a,in,V **k,V **v,int nk,Env *e){(void)e;return bi_##nm(a,n,k,v,nk);}
#define BIE(nm) static MS V *bi_w_##nm(V **a,in,V **k,V **v,int nk,Env *e){(void)k;(void)v;(void)nk;return bi_##nm(a,n,e);}
#define BIKWE(nm) static MS V *bi_w_##nm(V **a,in,V **k,V **v,int nk,Env *e){return bi_##nm(a,n,k,v,nk,e);}
BIKWE(print)
BI0(len) BI0(range) BI0(type) BI0(int) BI0(float) BIE(str) BI0(list) BI0(bool)
BIKW(dict) BIKW(ktable) BI0(set)
BI0(sum) BI0(avg) BI0(min) BI0(max) BI0(dot) BI0(mmul) BI0(abs)
BI0(band) BI0(bor) BI0(bxor) BI0(bnot) BI0(shl) BI0(shr)
BI0(sqrt) BI0(floor) BI0(ceil) BI0(exp) BI0(log) BI0(sin) BI0(cos) BI0(tan)
BI0(bin) BI0(asof_sort) BI0(asof_bin) BI0(asof_index) BI0(asof_index_count)
static V *bi_parse_check(V **a, int n);
BI0(parse_check)
BIKWE(sort) BI0(reverse) BI0(zip) BI0(enumerate)
BIE(map) BIE(filter) BIKWE(sorted)
BIKW(table) BI0(columns) BI0(shape) BI0(head) BI0(tail) BI0(sublist) BI0(drop) BI0(catenate) BI0(join) BI0(group) BI0(group_sum) BI0(take)
BI0(append) BI0(pop) BI0(keys) BI0(values) BI0(next)
BI0(input) BI0(readline) BI0(wait) BI0(repr)
BI0(input_get_hz) BI0(input_set_hz)
BI0(input_get_x) BI0(input_get_y) BI0(input_get_wheel)
BI0(input_key_down) BI0(input_keys_clear)
BI0(input_set_x) BI0(input_set_y) BI0(input_set_wheel)
BI0(input_get_qwerty) BI0(input_set_own_gui) BI0(input_qwerty_reload)
BI0(datetime) BI0(format_datetime) BI0(date) BI0(format_date) BI0(format_time)
static MS V *bi_w_time_ms(V **a,in,V **k,V **v,int nk,Env *e){
    (void)k;(void)v;(void)nk;(void)e;return bi_time_ms_builtin(a,n);}
BI0(fread) BI0(fwrite) BI0(readlines) BI0(listdir) BI0(walk) BI0(stat)
BI0(path_join) BI0(path_exists) BI0(path_isdir) BI0(path_isfile)
BI0(path_basename) BI0(path_dirname) BI0(path_splitext)
BI0(getcwd) BI0(mkdir) BI0(getenv) BI0(sh) BI0(machine)
BI0(re_findall) BI0(re_sub) BI0(re_match) BI0(re_split)
BI0(json_loads) BI0(json_dumps) BI0(json_load) BI0(json_dump)
BI0(any) BI0(all) BI0(isinstance_class) BI0(hasattr) BI0(getattr) BI0(char) BI0(chr) BI0(ord) BI0(hex)
static V *bi_parse_check(V **a, int n) {
    char err[256];
    P(n < 1 || a[0]->t != T_STR, v_err("parse_check(src)"))
    int ok = shakti_parse_check(a[0]->s, err, sizeof err);
    V *d = v_dict_empty();
    v_dict_put(d, "ok", v_bool(ok));
    v_dict_put(d, "error", v_str(ok ? "" : err));
    return d;
}
static V *bi_eval(V **a, int n, Env *e) {
    Node *prog;
    V *r;
    Env *root = e;
    P(n < 1 || a[0]->t != T_STR, v_err("eval(src)"));
    /* Bind into the root environment so session state persists across
     * calls from nested functions (e.g. Studio IPC server handlers). */
    while (root && root->parent) root = root->parent;
    if (!root) root = e;
    g_error = 0;
    if (g_error_val) { v_free(g_error_val); g_error_val = NULL; }
    prog = parse(a[0]->s);
    if (g_error) {
        r = g_error_val ? g_error_val : v_err("eval: parse error");
        g_error_val = NULL;
        g_error = 0;
        if (prog) node_free(prog);
        return r;
    }
    if (!prog) return v_err("eval: parse failed");
    r = eval(prog, root);
    node_free(prog);
    if (g_returning) {
        shakti_clear_flow();
        v_free(r);
        return v_err("eval: return outside a function");
    }
    if (g_error) {
        V *er = g_error_val ? g_error_val : v_err("eval: runtime error");
        g_error_val = NULL;
        g_error = 0;
        v_free(r);
        return er;
    }
    if (!r) return v_nil();
    return r;
}
#ifdef SHAKTI_HAVE_TALK
BI0(talk_listen) BI0(talk_set_locale) BI0(talk_set_model)
#endif
#ifdef SHAKTI_HAVE_SYNTH
BI0(synth_open) BI0(synth_open_audio) BI0(synth_close) BI0(synth_alive) BI0(synth_tick)
BI0(synth_set_steps) BI0(synth_steps) BI0(synth_step_pos) BI0(synth_spectrum) BI0(synth_set_metro) BI0(synth_metro_on)
BI0(synth_set_metro_sound) BI0(synth_metro_sound) BI0(synth_set_mute) BI0(synth_mute_on)
BI0(synth_note_on) BI0(synth_note_off) BI0(synth_set_bpm) BI0(synth_bpm)
BI0(synth_set_tuning) BI0(synth_tuning)
BI0(synth_set_level) BI0(synth_level) BI0(synth_set_cutoff) BI0(synth_cutoff)
BI0(synth_set_reso) BI0(synth_reso)
BI0(synth_set_attack) BI0(synth_attack) BI0(synth_set_decay) BI0(synth_decay)
BI0(synth_set_sustain) BI0(synth_sustain) BI0(synth_set_release) BI0(synth_release)
BI0(synth_set_reverb) BI0(synth_reverb) BI0(synth_set_pitch_bend) BI0(synth_pitch_bend)
BI0(synth_set_mod) BI0(synth_mod)
    BI0(synth_set_seq_row) BI0(synth_play) BI0(synth_playing)BI0(synth_mouse_press) BI0(synth_mouse_release) BI0(synth_set_viz) BI0(synth_viz_mode) BI0(synth_set_skin) BI0(synth_skin) BI0(synth_set_preset) BI0(synth_preset) BI0(synth_preset_name) BI0(synth_vu)
BI0(synth_load_sample) BI0(synth_sample_loaded) BI0(synth_sample_name)
BI0(synth_set_row_note) BI0(synth_row_note)
BI0(synth_looper_rec) BI0(synth_looper_play) BI0(synth_looper_clear) BI0(synth_looper_overdub)
BI0(synth_looper_rec_on) BI0(synth_looper_play_on) BI0(synth_looper_has_loop)
#endif
#ifdef SHAKTI_HAVE_GFX
BI0(gfx_open) BI0(gfx_close) BI0(gfx_alive) BI0(gfx_available) BI0(gfx_tick) BI0(gfx_sync_keys)
BI0(gfx_clear) BI0(gfx_fill_rect) BI0(gfx_line) BI0(gfx_fill_circle)
BI0(gfx_click_pending) BI0(gfx_click_x) BI0(gfx_click_y) BI0(gfx_consume_click)
BI0(gfx_mouse_x) BI0(gfx_mouse_y) BI0(gfx_mouse_down)
BI0(gfx_text) BI0(gfx_text_width) BI0(gfx_copy_rect)
#endif
#ifdef SHAKTI_HAVE_SONICPI
BI0(sonicpi_bpm) BI0(sonicpi_configure) BI0(sonicpi_play) BI0(sonicpi_send)
BI0(sonicpi_stop) BI0(sonicpi_synth)
#endif
#ifdef SHAKTI_HAVE_DSP
BI0(dsp_ratio_freq) BI0(dsp_ratio_cents) BI0(dsp_ratio_reduce) BI0(dsp_perfect7)
BI0(dsp_degree_freq) BI0(dsp_et_cents) BI0(dsp_et_delta)
#endif
#ifdef SHAKTI_HAVE_STEM
BI0(stem_open) BI0(stem_close) BI0(stem_alive) BI0(stem_process) BI0(stem_set_gains)
BI0(stem_gains) BI0(stem_latency_ms) BI0(stem_mix) BI0(stem_separate_file) BI0(stem_info)
BI0(stem_load_ml) BI0(stem_unload_ml) BI0(stem_ml_info) BI0(stem_write_ml_synth)
BI0(stem_ml_spike) BI0(stem_separate_file_ml)
BI0(stem_si_sdr) BI0(stem_read_wav) BI0(stem_write_wav)
#endif
#ifdef SHAKTI_HAVE_PDF
BI0(pdf_create) BI0(pdf_add_page) BI0(pdf_text_at) BI0(pdf_save) BI0(pdf_open)
BI0(pdf_page_count) BI0(pdf_info) BI0(pdf_text) BI0(pdf_close)
#endif
#ifdef SHAKTI_HAVE_MIDI
BI0(midi_open) BI0(midi_close) BI0(midi_alive) BI0(midi_backend) BI0(midi_list)
BI0(midi_connect) BI0(midi_disconnect) BI0(midi_note_on) BI0(midi_note_off)
BI0(midi_cc) BI0(midi_program) BI0(midi_raw) BI0(midi_poll)
#endif
#ifdef SHAKTI_HAVE_IEFS
BI0(iefs_save) BI0(iefs_load) BI0(iefs_map) BI0(iefs_direct_available)
BI0(iefs_uring_available) BI0(iefs_libaio_available) BI0(iefs_dumps) BI0(iefs_loads)
BI0(compress) BI0(decompress)
#ifdef SHAKTI_HAVE_HDB
BI0(hdb_open) BI0(hdb_close) BI0(hdb_create) BI0(hdb_write) BI0(hdb_parts) BI0(hdb_map)
BI0(hdb_load_part) BI0(hdb_load) BI0(hdb_scan) BI0(hdb_next) BI0(hdb_current)
#else
#define SHAKTI_STUB0(name) static V *bi_##name(V **a, int n) { (void)a; (void)n; return v_err(#name ": not in this build"); }
SHAKTI_STUB0(hdb_open) SHAKTI_STUB0(hdb_close) SHAKTI_STUB0(hdb_create) SHAKTI_STUB0(hdb_write)
SHAKTI_STUB0(hdb_parts) SHAKTI_STUB0(hdb_map) SHAKTI_STUB0(hdb_load_part) SHAKTI_STUB0(hdb_load)
SHAKTI_STUB0(hdb_scan) SHAKTI_STUB0(hdb_next) SHAKTI_STUB0(hdb_current)
#undef SHAKTI_STUB0
BI0(hdb_open) BI0(hdb_close) BI0(hdb_create) BI0(hdb_write) BI0(hdb_parts) BI0(hdb_map)
BI0(hdb_load_part) BI0(hdb_load) BI0(hdb_scan) BI0(hdb_next) BI0(hdb_current)
#endif
#ifdef SHAKTI_HAVE_HLD
BI0(hld_encode) BI0(hld_decode)
#else
#define SHAKTI_STUB0(name) static V *bi_##name(V **a, int n) { (void)a; (void)n; return v_err(#name ": not in this build"); }
SHAKTI_STUB0(hld_encode) SHAKTI_STUB0(hld_decode)
#undef SHAKTI_STUB0
BI0(hld_encode) BI0(hld_decode)
#endif
#else
#define SHAKTI_STUB0(name) static V *bi_##name(V **a, int n) { (void)a; (void)n; return v_err(#name ": not in this build"); }
SHAKTI_STUB0(compress) SHAKTI_STUB0(decompress)
SHAKTI_STUB0(iefs_dumps) SHAKTI_STUB0(iefs_loads)
SHAKTI_STUB0(iefs_uring_available) SHAKTI_STUB0(iefs_libaio_available)
SHAKTI_STUB0(hdb_open) SHAKTI_STUB0(hdb_close) SHAKTI_STUB0(hdb_create) SHAKTI_STUB0(hdb_write)
SHAKTI_STUB0(hdb_parts) SHAKTI_STUB0(hdb_map) SHAKTI_STUB0(hdb_load_part) SHAKTI_STUB0(hdb_load)
SHAKTI_STUB0(hdb_scan) SHAKTI_STUB0(hdb_next) SHAKTI_STUB0(hdb_current)
SHAKTI_STUB0(hld_encode) SHAKTI_STUB0(hld_decode)
#undef SHAKTI_STUB0
BI0(compress) BI0(decompress)
BI0(iefs_dumps) BI0(iefs_loads) BI0(iefs_uring_available) BI0(iefs_libaio_available)
BI0(hdb_open) BI0(hdb_close) BI0(hdb_create) BI0(hdb_write) BI0(hdb_parts) BI0(hdb_map)
BI0(hdb_load_part) BI0(hdb_load) BI0(hdb_scan) BI0(hdb_next) BI0(hdb_current)
BI0(hld_encode) BI0(hld_decode)
#endif
BIE(eval)
#ifdef SHAKTI_HAVE_IPC
BI0(ipc_accept) BI0(ipc_close) BI0(ipc_connect) BI0(ipc_join) BI0(ipc_listen)
BI0(ipc_poll) BI0(ipc_publish) BI0(ipc_recv) BI0(ipc_recv_bin) BI0(ipc_recv_msg)
BI0(ipc_recv_msg_nowait) BI0(ipc_recv_nowait) BI0(ipc_recv_nowait_bin)
BI0(ipc_recv_req) BI0(ipc_recv_req_nowait) BI0(ipc_rdma_available) BI0(ipc_reply)
BI0(ipc_send) BI0(ipc_send_async) BI0(ipc_send_n) BI0(ipc_send_sync)
BI0(ipc_set_nonblock) BI0(ipc_shm_attach) BI0(ipc_shm_broadcast_attach)
BI0(ipc_shm_broadcast_create) BI0(ipc_shm_close) BI0(ipc_shm_create)
BI0(ipc_shm_open) BI0(ipc_shm_view)
#endif
BI0(graph_create) BI0(graph_add) BI0(graph_query) BI0(graph_neighbors) BI0(graph_path)
BI0(graph_from_table) BI0(graph_to_table) BI0(graph_count) BI0(graph_clear)
BI0(rest_request) BI0(rest_get) BI0(rest_post) BI0(rest_put) BI0(rest_delete)
BI0(rest_listen) BI0(rest_listen_tls) BI0(rest_accept) BI0(rest_read) BI0(rest_write) BI0(rest_close)
BI0(rest_set_nonblock)
BI0(ws_connect) BI0(ws_accept) BI0(ws_send) BI0(ws_send_bin) BI0(ws_recv) BI0(ws_poll)
BI0(ws_close) BI0(ws_set_nonblock)
BIE(server_serve)
BI0(pcm_open) BI0(pcm_write) BI0(pcm_close)
#undef BI0
#undef BIKW
#undef BIE
#undef BIKWE
typedef struct { const char *name; BiCall fn; } BiEntry;
static int bi_name_cmp(const void *va, const void *vb) {
    return strcmp(((const BiEntry *)va)->name, ((const BiEntry *)vb)->name);
}
static const BiEntry bi_tab[] = {
    {"abs", bi_w_abs},
    {"all", bi_w_all},
    {"any", bi_w_any},
    {"append", bi_w_append},
    {"asof_bin", bi_w_asof_bin},
    {"asof_index", bi_w_asof_index},
    {"asof_index_count", bi_w_asof_index_count},
    {"asof_sort", bi_w_asof_sort},
    {"avg", bi_w_avg},
    {"band", bi_w_band},
    {"bin", bi_w_bin},
    {"bnot", bi_w_bnot},
    {"bool", bi_w_bool},
    {"bor", bi_w_bor},
    {"bxor", bi_w_bxor},
    {"catenate", bi_w_catenate},
    {"ceil", bi_w_ceil},
    {"char", bi_w_char},
    {"chr", bi_w_chr},
    {"columns", bi_w_columns},
    {"compress", bi_w_compress},
    {"cos", bi_w_cos},
    {"date", bi_w_date},
    {"datetime", bi_w_datetime},
    {"decompress", bi_w_decompress},
    {"dict", bi_w_dict},
    {"dot", bi_w_dot},
    {"drop", bi_w_drop},
#ifdef SHAKTI_HAVE_DSP
    {"dsp_degree_freq", bi_w_dsp_degree_freq},
    {"dsp_et_cents", bi_w_dsp_et_cents},
    {"dsp_et_delta", bi_w_dsp_et_delta},
    {"dsp_perfect7", bi_w_dsp_perfect7},
    {"dsp_ratio_cents", bi_w_dsp_ratio_cents},
    {"dsp_ratio_freq", bi_w_dsp_ratio_freq},
    {"dsp_ratio_reduce", bi_w_dsp_ratio_reduce},
#endif
    {"enumerate", bi_w_enumerate},
    {"eval", bi_w_eval},
    {"exp", bi_w_exp},
    {"filter", bi_w_filter},
    {"float", bi_w_float},
    {"floor", bi_w_floor},
    {"format_date", bi_w_format_date},
    {"format_datetime", bi_w_format_datetime},
    {"format_time", bi_w_format_time},
    {"getattr", bi_w_getattr},
    {"getcwd", bi_w_getcwd},
    {"getenv", bi_w_getenv},
#ifdef SHAKTI_HAVE_GFX
    {"gfx_alive", bi_w_gfx_alive},
    {"gfx_available", bi_w_gfx_available},
    {"gfx_clear", bi_w_gfx_clear},
    {"gfx_click_pending", bi_w_gfx_click_pending},
    {"gfx_click_x", bi_w_gfx_click_x},
    {"gfx_click_y", bi_w_gfx_click_y},
    {"gfx_close", bi_w_gfx_close},
    {"gfx_consume_click", bi_w_gfx_consume_click},
    {"gfx_copy_rect", bi_w_gfx_copy_rect},
    {"gfx_fill_circle", bi_w_gfx_fill_circle},
    {"gfx_fill_rect", bi_w_gfx_fill_rect},
    {"gfx_line", bi_w_gfx_line},
    {"gfx_mouse_down", bi_w_gfx_mouse_down},
    {"gfx_mouse_x", bi_w_gfx_mouse_x},
    {"gfx_mouse_y", bi_w_gfx_mouse_y},
    {"gfx_open", bi_w_gfx_open},
    {"gfx_sync_keys", bi_w_gfx_sync_keys},
    {"gfx_text", bi_w_gfx_text},
    {"gfx_text_width", bi_w_gfx_text_width},
    {"gfx_tick", bi_w_gfx_tick},
#endif
    {"graph_add", bi_w_graph_add},
    {"graph_clear", bi_w_graph_clear},
    {"graph_count", bi_w_graph_count},
    {"graph_create", bi_w_graph_create},
    {"graph_from_table", bi_w_graph_from_table},
    {"graph_neighbors", bi_w_graph_neighbors},
    {"graph_path", bi_w_graph_path},
    {"graph_query", bi_w_graph_query},
    {"graph_to_table", bi_w_graph_to_table},
    {"group", bi_w_group},
    {"group_sum", bi_w_group_sum},
    {"hasattr", bi_w_hasattr},
    {"hdb_close", bi_w_hdb_close},
    {"hdb_create", bi_w_hdb_create},
    {"hdb_current", bi_w_hdb_current},
    {"hdb_load", bi_w_hdb_load},
    {"hdb_load_part", bi_w_hdb_load_part},
    {"hdb_map", bi_w_hdb_map},
    {"hdb_next", bi_w_hdb_next},
    {"hdb_open", bi_w_hdb_open},
    {"hdb_parts", bi_w_hdb_parts},
    {"hdb_scan", bi_w_hdb_scan},
    {"hdb_write", bi_w_hdb_write},
    {"head", bi_w_head},
    {"hex", bi_w_hex},
    {"hld_decode", bi_w_hld_decode},
    {"hld_encode", bi_w_hld_encode},
#ifdef SHAKTI_HAVE_IEFS
    {"iefs_direct_available", bi_w_iefs_direct_available},
    {"iefs_dumps", bi_w_iefs_dumps},
    {"iefs_libaio_available", bi_w_iefs_libaio_available},
    {"iefs_load", bi_w_iefs_load},
    {"iefs_loads", bi_w_iefs_loads},
    {"iefs_map", bi_w_iefs_map},
    {"iefs_save", bi_w_iefs_save},
    {"iefs_uring_available", bi_w_iefs_uring_available},
#else
    {"iefs_dumps", bi_w_iefs_dumps},
    {"iefs_libaio_available", bi_w_iefs_libaio_available},
    {"iefs_loads", bi_w_iefs_loads},
    {"iefs_uring_available", bi_w_iefs_uring_available},
#endif
    {"input", bi_w_input},
    {"input_get_hz", bi_w_input_get_hz},
    {"input_get_qwerty", bi_w_input_get_qwerty},
    {"input_get_wheel", bi_w_input_get_wheel},
    {"input_get_x", bi_w_input_get_x},
    {"input_get_y", bi_w_input_get_y},
    {"input_key_down", bi_w_input_key_down},
    {"input_keys_clear", bi_w_input_keys_clear},
    {"input_qwerty_reload", bi_w_input_qwerty_reload},
    {"input_set_hz", bi_w_input_set_hz},
    {"input_set_own_gui", bi_w_input_set_own_gui},
    {"input_set_wheel", bi_w_input_set_wheel},
    {"input_set_x", bi_w_input_set_x},
    {"input_set_y", bi_w_input_set_y},
    {"instanceof", bi_w_isinstance_class},
    {"int", bi_w_int},
#ifdef SHAKTI_HAVE_IPC
    {"ipc_accept", bi_w_ipc_accept},
    {"ipc_close", bi_w_ipc_close},
    {"ipc_connect", bi_w_ipc_connect},
    {"ipc_join", bi_w_ipc_join},
    {"ipc_listen", bi_w_ipc_listen},
    {"ipc_poll", bi_w_ipc_poll},
    {"ipc_publish", bi_w_ipc_publish},
    {"ipc_rdma_available", bi_w_ipc_rdma_available},
    {"ipc_recv", bi_w_ipc_recv},
    {"ipc_recv_bin", bi_w_ipc_recv_bin},
    {"ipc_recv_msg", bi_w_ipc_recv_msg},
    {"ipc_recv_msg_nowait", bi_w_ipc_recv_msg_nowait},
    {"ipc_recv_nowait", bi_w_ipc_recv_nowait},
    {"ipc_recv_nowait_bin", bi_w_ipc_recv_nowait_bin},
    {"ipc_recv_req", bi_w_ipc_recv_req},
    {"ipc_recv_req_nowait", bi_w_ipc_recv_req_nowait},
    {"ipc_reply", bi_w_ipc_reply},
    {"ipc_send", bi_w_ipc_send},
    {"ipc_send_async", bi_w_ipc_send_async},
    {"ipc_send_n", bi_w_ipc_send_n},
    {"ipc_send_sync", bi_w_ipc_send_sync},
    {"ipc_set_nonblock", bi_w_ipc_set_nonblock},
    {"ipc_shm_attach", bi_w_ipc_shm_attach},
    {"ipc_shm_broadcast_attach", bi_w_ipc_shm_broadcast_attach},
    {"ipc_shm_broadcast_create", bi_w_ipc_shm_broadcast_create},
    {"ipc_shm_close", bi_w_ipc_shm_close},
    {"ipc_shm_create", bi_w_ipc_shm_create},
    {"ipc_shm_open", bi_w_ipc_shm_open},
    {"ipc_shm_view", bi_w_ipc_shm_view},
#endif
    {"isinstance", bi_w_isinstance_class},
    {"join", bi_w_join},
    {"json_dump", bi_w_json_dump},
    {"json_dumps", bi_w_json_dumps},
    {"json_load", bi_w_json_load},
    {"json_loads", bi_w_json_loads},
    {"keys", bi_w_keys},
    {"ktable", bi_w_ktable},
    {"len", bi_w_len},
    {"list", bi_w_list},
    {"listdir", bi_w_listdir},
    {"log", bi_w_log},
    {"machine", bi_w_machine},
    {"map", bi_w_map},
    {"max", bi_w_max},
#ifdef SHAKTI_HAVE_MIDI
    {"midi_alive", bi_w_midi_alive},
    {"midi_backend", bi_w_midi_backend},
    {"midi_cc", bi_w_midi_cc},
    {"midi_close", bi_w_midi_close},
    {"midi_connect", bi_w_midi_connect},
    {"midi_disconnect", bi_w_midi_disconnect},
    {"midi_list", bi_w_midi_list},
    {"midi_note_off", bi_w_midi_note_off},
    {"midi_note_on", bi_w_midi_note_on},
    {"midi_open", bi_w_midi_open},
    {"midi_poll", bi_w_midi_poll},
    {"midi_program", bi_w_midi_program},
    {"midi_raw", bi_w_midi_raw},
#endif
    {"min", bi_w_min},
    {"mkdir", bi_w_mkdir},
    {"mmul", bi_w_mmul},
    {"next", bi_w_next},
    {"ord", bi_w_ord},
    {"parse_check", bi_w_parse_check},
    {"path_basename", bi_w_path_basename},
    {"path_dirname", bi_w_path_dirname},
    {"path_exists", bi_w_path_exists},
    {"path_isdir", bi_w_path_isdir},
    {"path_isfile", bi_w_path_isfile},
    {"path_join", bi_w_path_join},
    {"path_splitext", bi_w_path_splitext},
    {"pcm_close", bi_w_pcm_close},
    {"pcm_open", bi_w_pcm_open},
    {"pcm_write", bi_w_pcm_write},
#ifdef SHAKTI_HAVE_PDF
    {"pdf_add_page", bi_w_pdf_add_page},
    {"pdf_close", bi_w_pdf_close},
    {"pdf_create", bi_w_pdf_create},
    {"pdf_info", bi_w_pdf_info},
    {"pdf_open", bi_w_pdf_open},
    {"pdf_page_count", bi_w_pdf_page_count},
    {"pdf_save", bi_w_pdf_save},
    {"pdf_text", bi_w_pdf_text},
    {"pdf_text_at", bi_w_pdf_text_at},
#endif
    {"pop", bi_w_pop},
    {"print", bi_w_print},
    {"range", bi_w_range},
    {"re_findall", bi_w_re_findall},
    {"re_match", bi_w_re_match},
    {"re_split", bi_w_re_split},
    {"re_sub", bi_w_re_sub},
    {"read", bi_w_fread},
    {"readline", bi_w_readline},
    {"readlines", bi_w_readlines},
    {"repr", bi_w_repr},
    {"rest_accept", bi_w_rest_accept},
    {"rest_close", bi_w_rest_close},
    {"rest_delete", bi_w_rest_delete},
    {"rest_get", bi_w_rest_get},
    {"rest_listen", bi_w_rest_listen},
    {"rest_listen_tls", bi_w_rest_listen_tls},
    {"rest_post", bi_w_rest_post},
    {"rest_put", bi_w_rest_put},
    {"rest_read", bi_w_rest_read},
    {"rest_request", bi_w_rest_request},
    {"rest_set_nonblock", bi_w_rest_set_nonblock},
    {"rest_write", bi_w_rest_write},
    {"reverse", bi_w_reverse},
    {"server_serve", bi_w_server_serve},
    {"set", bi_w_set},
    {"sh", bi_w_sh},
    {"shape", bi_w_shape},
    {"shl", bi_w_shl},
    {"shr", bi_w_shr},
    {"sin", bi_w_sin},
#ifdef SHAKTI_HAVE_SONICPI
    {"sonicpi_bpm", bi_w_sonicpi_bpm},
    {"sonicpi_configure", bi_w_sonicpi_configure},
    {"sonicpi_play", bi_w_sonicpi_play},
    {"sonicpi_send", bi_w_sonicpi_send},
    {"sonicpi_stop", bi_w_sonicpi_stop},
    {"sonicpi_synth", bi_w_sonicpi_synth},
#endif
    {"sort", bi_w_sort},
    {"sorted", bi_w_sorted},
    {"sqrt", bi_w_sqrt},
    {"stat", bi_w_stat},
#ifdef SHAKTI_HAVE_STEM
    {"stem_alive", bi_w_stem_alive},
    {"stem_close", bi_w_stem_close},
    {"stem_gains", bi_w_stem_gains},
    {"stem_info", bi_w_stem_info},
    {"stem_latency_ms", bi_w_stem_latency_ms},
    {"stem_load_ml", bi_w_stem_load_ml},
    {"stem_mix", bi_w_stem_mix},
    {"stem_ml_info", bi_w_stem_ml_info},
    {"stem_ml_spike", bi_w_stem_ml_spike},
    {"stem_open", bi_w_stem_open},
    {"stem_process", bi_w_stem_process},
    {"stem_read_wav", bi_w_stem_read_wav},
    {"stem_separate_file", bi_w_stem_separate_file},
    {"stem_separate_file_ml", bi_w_stem_separate_file_ml},
    {"stem_set_gains", bi_w_stem_set_gains},
    {"stem_si_sdr", bi_w_stem_si_sdr},
    {"stem_unload_ml", bi_w_stem_unload_ml},
    {"stem_write_ml_synth", bi_w_stem_write_ml_synth},
    {"stem_write_wav", bi_w_stem_write_wav},
#endif
    {"str", bi_w_str},
    {"sublist", bi_w_sublist},
    {"sum", bi_w_sum},
#ifdef SHAKTI_HAVE_SYNTH
    {"synth_alive", bi_w_synth_alive},
    {"synth_attack", bi_w_synth_attack},
    {"synth_bpm", bi_w_synth_bpm},
    {"synth_close", bi_w_synth_close},
    {"synth_cutoff", bi_w_synth_cutoff},
    {"synth_decay", bi_w_synth_decay},
    {"synth_level", bi_w_synth_level},
    {"synth_load_sample", bi_w_synth_load_sample},
    {"synth_looper_clear", bi_w_synth_looper_clear},
    {"synth_looper_has_loop", bi_w_synth_looper_has_loop},
    {"synth_looper_overdub", bi_w_synth_looper_overdub},
    {"synth_looper_play", bi_w_synth_looper_play},
    {"synth_looper_play_on", bi_w_synth_looper_play_on},
    {"synth_looper_rec", bi_w_synth_looper_rec},
    {"synth_looper_rec_on", bi_w_synth_looper_rec_on},
    {"synth_metro_on", bi_w_synth_metro_on},
    {"synth_metro_sound", bi_w_synth_metro_sound},
    {"synth_mod", bi_w_synth_mod},
    {"synth_mouse_press", bi_w_synth_mouse_press},
    {"synth_mouse_release", bi_w_synth_mouse_release},
    {"synth_mute_on", bi_w_synth_mute_on},
    {"synth_note_off", bi_w_synth_note_off},
    {"synth_note_on", bi_w_synth_note_on},
    {"synth_open", bi_w_synth_open},
    {"synth_open_audio", bi_w_synth_open_audio},
    {"synth_pitch_bend", bi_w_synth_pitch_bend},
    {"synth_play", bi_w_synth_play},
    {"synth_playing", bi_w_synth_playing},
    {"synth_preset", bi_w_synth_preset},
    {"synth_preset_name", bi_w_synth_preset_name},
    {"synth_release", bi_w_synth_release},
    {"synth_reso", bi_w_synth_reso},
    {"synth_reverb", bi_w_synth_reverb},
    {"synth_row_note", bi_w_synth_row_note},
    {"synth_sample_loaded", bi_w_synth_sample_loaded},
    {"synth_sample_name", bi_w_synth_sample_name},
    {"synth_set_attack", bi_w_synth_set_attack},
    {"synth_set_bpm", bi_w_synth_set_bpm},
    {"synth_set_cutoff", bi_w_synth_set_cutoff},
    {"synth_set_decay", bi_w_synth_set_decay},
    {"synth_set_level", bi_w_synth_set_level},
    {"synth_set_metro", bi_w_synth_set_metro},
    {"synth_set_metro_sound", bi_w_synth_set_metro_sound},
    {"synth_set_mod", bi_w_synth_set_mod},
    {"synth_set_mute", bi_w_synth_set_mute},
    {"synth_set_pitch_bend", bi_w_synth_set_pitch_bend},
    {"synth_set_preset", bi_w_synth_set_preset},
    {"synth_set_release", bi_w_synth_set_release},
    {"synth_set_reso", bi_w_synth_set_reso},
    {"synth_set_reverb", bi_w_synth_set_reverb},
    {"synth_set_row_note", bi_w_synth_set_row_note},
    {"synth_set_seq_row", bi_w_synth_set_seq_row},
    {"synth_set_skin", bi_w_synth_set_skin},
    {"synth_set_steps", bi_w_synth_set_steps},
    {"synth_set_sustain", bi_w_synth_set_sustain},
    {"synth_set_tuning", bi_w_synth_set_tuning},
    {"synth_set_viz", bi_w_synth_set_viz},
    {"synth_skin", bi_w_synth_skin},
    {"synth_spectrum", bi_w_synth_spectrum},
    {"synth_step_pos", bi_w_synth_step_pos},
    {"synth_steps", bi_w_synth_steps},
    {"synth_sustain", bi_w_synth_sustain},
    {"synth_tick", bi_w_synth_tick},
    {"synth_tuning", bi_w_synth_tuning},
    {"synth_viz_mode", bi_w_synth_viz_mode},
    {"synth_vu", bi_w_synth_vu},
#endif
    {"table", bi_w_table},
    {"tail", bi_w_tail},
    {"take", bi_w_take},
#ifdef SHAKTI_HAVE_TALK
    {"talk_listen", bi_w_talk_listen},
    {"talk_set_locale", bi_w_talk_set_locale},
    {"talk_set_model", bi_w_talk_set_model},
#endif
    {"tan", bi_w_tan},
    {"time_ms", bi_w_time_ms},
    {"type", bi_w_type},
    {"values", bi_w_values},
    {"wait", bi_w_wait},
    {"walk", bi_w_walk},
    {"write", bi_w_fwrite},
    {"ws_accept", bi_w_ws_accept},
    {"ws_close", bi_w_ws_close},
    {"ws_connect", bi_w_ws_connect},
    {"ws_poll", bi_w_ws_poll},
    {"ws_recv", bi_w_ws_recv},
    {"ws_send", bi_w_ws_send},
    {"ws_send_bin", bi_w_ws_send_bin},
    {"ws_set_nonblock", bi_w_ws_set_nonblock},
    {"zip", bi_w_zip},
};
static BiCall bi_find(const char *name) {
    BiEntry key = {name, NULL};
    const BiEntry *hit = bsearch(&key, bi_tab, sizeof bi_tab / sizeof bi_tab[0], sizeof *hit, bi_name_cmp);
    return hit ? hit->fn : NULL;
}
/* Path arguments of file-touching builtins (safe-mode confinement). idx2 < 0
 * when the builtin takes a single path. Sorted by name for bsearch. */
typedef struct { const char *name; signed char idx, write, idx2, write2; } BiFsArg;
static const BiFsArg bi_fs_args[] = {
    {"iefs_load", 0, 0, -1, 0},
    {"iefs_map", 0, 0, -1, 0},
    {"iefs_save", 1, 1, -1, 0},
    {"json_dump", 1, 1, -1, 0},
    {"json_load", 0, 0, -1, 0},
    {"listdir", 0, 0, -1, 0},
    {"load", 0, 0, -1, 0},
    {"load_context", 0, 0, -1, 0},
    {"mkdir", 0, 1, -1, 0},
    {"pdf_open", 0, 0, -1, 0},
    {"pdf_save", 1, 1, -1, 0},
    {"read", 0, 0, -1, 0},
    {"readlines", 0, 0, -1, 0},
    {"save", 1, 1, -1, 0},
    {"save_context", 0, 1, -1, 0},
    {"stat", 0, 0, -1, 0},
    {"stem_load_ml", 0, 0, -1, 0},
    {"stem_read_wav", 0, 0, -1, 0},
    {"stem_separate_file", 0, 0, 1, 1},
    {"stem_separate_file_ml", 0, 0, 1, 1},
    {"stem_write_ml_synth", 0, 1, -1, 0},
    {"stem_write_wav", 0, 1, -1, 0},
    {"synth_load_sample", 0, 0, -1, 0},
    {"walk", 0, 0, -1, 0},
    {"write", 0, 1, -1, 0},
};
static int bi_fs_cmp(const void *a, const void *b) {
    return strcmp(((const BiFsArg *)a)->name, ((const BiFsArg *)b)->name);
}
static V *bi_fs_guard_one(const char *name, V **args, int nargs, int idx, int write) {
    char err[512];
    if (idx < 0 || idx >= nargs || !args[idx] || args[idx]->t != T_STR) return NULL;
    if (shakti_fs_check(args[idx]->s, write, err, sizeof err) == 0) return NULL;
    return v_errf("%s: %s", name, err);
}
static V *bi_fs_guard(const char *name, V **args, int nargs) {
    static int safe = -1;
    if (safe < 0) safe = shakti_safe_mode() ? 1 : 0;
    if (!safe) return NULL;
    BiFsArg key = {name, 0, 0, 0, 0};
    const BiFsArg *hit = bsearch(&key, bi_fs_args, sizeof bi_fs_args / sizeof bi_fs_args[0],
                                 sizeof *hit, bi_fs_cmp);
    if (!hit) return NULL;
    V *r = bi_fs_guard_one(name, args, nargs, hit->idx, hit->write);
    if (!r && hit->idx2 >= 0) r = bi_fs_guard_one(name, args, nargs, hit->idx2, hit->write2);
    return r;
}
static int bi_kw_true(V **kwn, V **kwv, int nkw, const char *name) {
    V *v = kw_get(kwn, kwv, nkw, name);
    if (!v) return 0;
    if (v->t == T_BOOL || v->t == T_INT) return v->j != 0;
    return 0;
}
extern V *subprocess_ex(V **a, int n, const char *dir_env);
static int bi_kw_known(const char *name, V **kwn, int nkw) {
    int i;
    if (nkw <= 0) return 1;
    if (!strcmp(name, "table") || !strcmp(name, "dict") || !strcmp(name, "ktable")) return 1;
    for (i = 0; i < nkw; i++) {
        const char *s = (kwn && kwn[i] && kwn[i]->t == T_STR) ? kwn[i]->s : "";
        int ok = 0;
        if (!strcmp(name, "print") && (!strcmp(s, "sep") || !strcmp(s, "end"))) ok = 1;
        if (!strcmp(name, "load") && (!strcmp(s, "exec") || !strcmp(s, "__dir__") ||
                                       !strcmp(s, "schema"))) ok = 1;
        if ((!strcmp(name, "sort") || !strcmp(name, "sorted")) && !strcmp(s, "key")) ok = 1;
        if (!ok) return 0;
    }
    return 1;
}
V *builtin_call(const char *name,V **args,int nargs,V **kwn,V **kwv,int nkw,Env *e){
    BiCall fn;
    if (!bi_kw_known(name, kwn, nkw)) {
        const char *s = (nkw > 0 && kwn && kwn[0] && kwn[0]->t == T_STR) ? kwn[0]->s : "?";
        return v_errf("unexpected keyword argument '%s'", s);
    }
    {
        V *denied = bi_fs_guard(name, args, nargs);
        if (denied) return denied;
    }
    if(!strcmp(name,"clock") || !strcmp(name,"timer")){
        struct timespec tb;
        clock_gettime(CLOCK_MONOTONIC, &tb);
        return v_float(tb.tv_sec + tb.tv_nsec / 1e9);
    }
    if(!strcmp(name,"exit")){
        int code = 0;
        if(nargs >= 1){
            if(args[0] && args[0]->t == T_ERR) return v_ref(args[0]);
            if(args[0] && (args[0]->t == T_INT || args[0]->t == T_CHAR || args[0]->t == T_BOOL))
                code = (int)args[0]->j;
            else if(args[0] && args[0]->t == T_FLOAT){
                int c;
                if(!float_as_int(args[0]->f, &c)) return v_err("exit: code out of range");
                code = c;
            } else return v_err("exit(code)");
        }
        exit(code);
    }
    if(!strcmp(name,"assert")){
        P(nargs<1,v_err("assert(condition[, message])"))
        if(args[0] && args[0]->t==T_ERR) return v_ref(args[0]);
        if(args[0] && args[0]->t==T_BVEC) return v_err("assert: condition is list[bool]");
        int ok=is_truthy(args[0]);   /* the truth `if` uses */
        if(!ok){
            const char *msg=nargs>1&&args[1]->t==T_STR?args[1]->s:"assertion failed";
            return v_errf("AssertionError: %s", msg);}
        return v_nil();}
    if(!strcmp(name,"save_context")){
        P(nargs<1 || args[0]->t != T_STR,v_err("save_context(path)"))
        return env_save(e,args[0]->s)?v_nil():v_err("save failed");}
    if(!strcmp(name,"load_context")){
        P(nargs<1 || args[0]->t != T_STR,v_err("load_context(path)"))
        return env_load(e,args[0]->s)?v_nil():v_err("load failed");}
    fn = bi_find(name);
    if(fn) return fn(args, nargs, kwn, kwv, nkw, e);
    if(!strcmp(name,"__apply__")){
        P(nargs<2,v_err("__apply__(f,args)"))
        V*fnv=args[0];V*arg=args[1];
        P(fnv->t!=T_FN,v_err("__apply__: not a function"))
        P(arg->t==T_LIST,builtin_call("__invoke__", (V*[]){fnv,arg}, 2, NULL, NULL, 0, e))
        V*al=v_list(1);al->L[0]=v_ref(arg);
        V*r=builtin_call("__invoke__", (V*[]){fnv,al}, 2, NULL, NULL, 0, e);
        v_free(al);return r;
    }
    if(!strcmp(name,"__invoke__")){
        P(nargs < 2, v_err("__invoke__(fn, args)"))
        V*fnv=args[0],*al=args[1];
        P(!fnv || fnv->t != T_FN, v_err("__invoke__: not a function"))
        P(!al || al->t != T_LIST, v_err("__invoke__: args must be a list"))
        P(fnv->n == -1,builtin_call(fnv->s, al->L, (int)al->n, NULL, NULL, 0, e))
        P(fnv->j < 0 || fnv->j >= fn_ast_n, v_err("__invoke__: bad function"))
        Env*ce=env_new(fnv->closure);
        {
            V *err = shakti_bind_params(ce, fnv, al->L, (int)al->n, NULL, NULL, 0);
            if (err) { env_leave(ce); return err; }
        }
        Node*body=fn_ast[(int)fnv->j];V*rv=eval_fn(body,ce);
        if(g_returning){g_returning=0;v_free(rv);rv=g_retval;g_retval=NULL;}
        env_leave(ce);return rv;
    }
    if(!strcmp(name,"load")) {
        if(!args || nargs < 1 || !args[0] || args[0]->t != T_STR) {
            return v_err("load(path), load(path, [column, ...]) or load(path, schema_dict)");
        }
        V *schema_kw = kw_get(kwn, kwv, nkw, "schema");
        if(schema_kw && schema_kw->t != T_DICT)
            return v_err("load: schema must be a dict of name:prototype");
        if(schema_kw && nargs > 1 && args[1] && args[1]->t == T_DICT)
            return v_err("load: schema given twice (positional and schema:)");
        int has_schema = schema_kw || (nargs > 1 && args[1] && args[1]->t == T_DICT);
#ifdef SHAKTI_HAVE_IEFS
        {
            const char *path = args[0]->s;
            size_t plen = strlen(path);
            if (plen >= 5 && !strcmp(path + plen - 5, ".iefs")) {
                if (has_schema) return v_err("load: schema only supported for .csv/.tsv");
                return iefs_store_read(path);
            }
        }
#endif
#ifndef _WIN32
        {
            struct stat sb;
            if (stat(args[0]->s, &sb) == 0 && S_ISDIR(sb.st_mode)) {
                if (has_schema) return v_err("load: schema only supported for .csv/.tsv");
                /* A data loader must not run code implicitly: spawning the
                 * directory's ./run helper requires an explicit exec:True. */
                if (!bi_kw_true(kwn, kwv, nkw, "exec"))
                    return v_err("load: path is a directory; pass exec:True to run its ./run helper");
                if (!shakti_exec_allowed())
                    return v_err("load: subprocess disabled (SHAKTI_SAFE or SHAKTI_ALLOW_EXEC=0)");
                int saved = open(".", O_RDONLY | O_CLOEXEC);
                if (saved < 0) return v_err("load: cannot open cwd");
                if (chdir(args[0]->s) != 0) {
                    close(saved);
                    return v_err("load: chdir");
                }
                V *dirkw = kw_get(kwn, kwv, nkw, "__dir__");
                V *result = subprocess_ex(args + 1, nargs - 1,
                                          (dirkw && dirkw->t == T_STR) ? dirkw->s : NULL);
                int fch = fchdir(saved);
                close(saved);
                if (fch != 0) {
                    if (result) v_free(result);
                    return v_err("load: fchdir");
                }
                if (result) return result;
                return v_err("load: subprocess (missing run in directory)");
            }
        }
#endif
        V *cols = NULL;
        V *schema = schema_kw;
        if(nargs > 2)
            return v_err("load(path), load(path, [column, ...]) or load(path, schema_dict)");
        if(nargs > 1) {
            if(!args[1]) {
                return v_err("load: second argument must be a list of columns or a schema dict");
            } else if(args[1]->t == T_LIST) {
                cols = args[1];
            } else if(args[1]->t == T_DICT) {
                schema = args[1];
            } else {
                return v_err("load: second argument must be a list of columns or a schema dict");
            }
        }
        return table_load(args[0]->s, cols, schema);
    }
    if(!strcmp(name,"save")) {
        if(nargs < 2 || args[1]->t != T_STR)
            return v_err("save(value, path)");
#ifdef SHAKTI_HAVE_IEFS
        {
            const char *path = args[1]->s;
            size_t plen = strlen(path);
            if (plen >= 5 && !strcmp(path + plen - 5, ".iefs")) {
                char err[256];
                err[0] = 0;
                if (iefs_store_write(args[0], path, IEFS_IO_AUTO, err, sizeof err) != 0) {
                    const char *e = iefs_last_error();
                    return v_err(e && e[0] ? e : (err[0] ? err : "save failed"));
                }
                return v_nil();
            }
        }
#endif
        if (table_save(args[0], args[1]->s))
            return v_err("save failed");
        return v_nil();
    }
    return v_errf("unknown builtin '%s'",name);
}
void builtin_register(Env *e){(void)e;}