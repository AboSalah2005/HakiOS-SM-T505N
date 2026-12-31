/* Sibling cluster buffers may share a UPL. Use XNU's per-UPL
     * exclusion and map only this request. Drop it on this same worker
     * before completion can commit or abort any of its pages. */
    if (len == 0) {
        error = 0;
    } else if ((error = buf_map_range(bp, &mapped)) == 0) {
        error = ufs_var_io(!(buf_flags(bp) & B_READ), offset, (uint8_t *)mapped, len);
        int unmap_error = buf_unmap_range(bp);
        if (unmap_error) {
            printf("ufs: var range unmap failed %d\n", unmap_error);
            if (!error) error = unmap_error;
        }
    }
    