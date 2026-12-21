/* Native service ordering, shared with offline RX/TX dispatch fixture. */
static POLY_COLD void ed_service(void)
{
#ifdef X0X_PERFORMANCE_USB_COMMAND
    if(!seq.song_audition && pu_native_service())return;
#endif
#ifdef X0X_EUCLIDEAN_USB_COMMAND
    if(!seq.song_audition && egu_service())return;
#endif
    const uint8_t *p;
    uint32_t n;
    if (!ota_frame_get(&p, &n) || n < 4u || p[0] != ED_HDR0 || p[1] != ED_HDR1 || p[2] != ED_HDR2)
        return;                                       /* not an editor frame: ota_service() reads it */
#ifdef X0X_PERFORMANCE_USB_COMMAND
    /* Wrong-cable/unready/stale native frames never fall through generic edits. */
    if(pu_native_reject_unowned(p,n))return;
#endif
    if (p[3] >= ED_SMP_BEGIN && p[3] <= ED_SMP_READ) {
        ed_handle(p, n);
        ota_frame_done();
        return;
    }
    {
        static uint8_t f[64];
        uint32_t k = n > sizeof f ? sizeof f : n, i;
        for (i = 0; i < k; i++)
            f[i] = p[i];
        ota_frame_done();
        ed_handle(f, k);
    }
}
