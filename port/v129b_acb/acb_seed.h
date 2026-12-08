/* 1.01a trie-seed bitmap, 76896 bytes (native VA 0x7255b0, mem32 dump
 * md5 b8daf9f54e3cd73d9cd3c7252f04bfda): a version-ladder reference with
 * no consumer in any rung, removed as dead data.  It must NOT be re-seeded:
 * copying the frozen bitmap into coder_init was the multi-chunk defect
 * (the allocator must start from the pristine image).  Bytes recoverable
 * from git history; this seed must not be re-instated. */

/* === 1.13b seeds (inherited by this rung): the two .data image blobs
 * re-seeded at every API entry (g113_seed_image_blobs), because both regions
 * double as the twin's scratch.
 *
 * Both blobs are the 1.13b island CARRIED FORWARD, and that is measured, not
 * assumed: acb_seed_v117_code is byte-identical to acb_seed_v113_code and
 * occurs verbatim in NO 1.17a/1.23c/1.29b/2.00c image (only in the 1.13b image
 * at DS:0x9BA0, where it is the first 1745 bytes of the DEC window);
 * acb_seed_v117_config is the 1.13b 138-byte block cut inside " Time " and
 * occurs in the 1.08b/1.13b images at DS:0xBE24/0xC3D4, never in 1.17a+.  The
 * same strings sit at DS:0xC649/0xC6EF on 1.17a, 0xCC0D/0xCCDF on 1.23c,
 * 0xC90D/0xC9CB on 1.29b and 0xC92D/0xC9EB on 2.00c, so this blob cannot be
 * sourced from any rung's own image -- it is the twin's snapshot (the
 * self-CRC text block whose CRC must be 0xC73F38D3, plus the 6 template
 * weights {270,33,11,3,2,1}, sum 320, and the message strings).
 * Reference census on the rung's own image (u32 and u16): DS:0x9BA0 and
 * DS:0xC3D4 have ZERO references on 1.17a/1.23c/1.29b/2.00c, so the re-seed
 * of these two blobs is port-only -- it feeds the retained g113 engine,
 * whose scratch they are; the rung's own engine is seeded from its own
 * tables.  Confirmed dynamically on the released 1.29b and 2.00c binaries: a
 * 1.13b archive is refused at the version gate ("For decompressing use ACB
 * 1.13." / "Process aborted", version_gate/gate/byte_68.LOG), so the 1.13b
 * decode path never runs there either. === */
static const char acb_seed_v117_code[1745] =
    "                 Associative Coder by Buyanovsky\n"
    "ACB 1.13b Copyright(c) 1994-95 Buyanovsky Georgii & Nuserov Timur 8.22.1995\n"
    "Internet E-mail: george@acb.alma-ata.su   fax:7_3272_623856  tel:7_3272_271317\n"
    "Usage: ACB <command> <[path\\]archive_name>[\"context_name] [<[path\\]mask>] [...]\n"
    "Command: b -Backup files to archive with recurse subdirectories\n"
    "   bf      -Backup only files to archive without recurse subdirectories\n"
    "bN | bfN   -Where N is size (Kb) of Volumes (enable multiple Volumes)\n"
    "   r       -Restore files from archive , l      -List archive contents\n"
    "   p[PSW]  -Error Protection           , c[PSW] -Error Correction\n"
    "   d[PSW]  -Deprotection of archive, where PSW -password (len<17) can be absent\n"
    "In case of deficit of disk space multivolume archive is created automatically!!\n"
    "Examples: ACB b win c:\\win  -packing of the catalogue WIN with subdirectories\n"
    "ACB b360 d:\\awin c:\\win\\*.* -packing in multivolume archive (by 360 Kb.)\n"
    "ACB r d:\\awin e:\\win3    -in catalogue WIN3 copy c:\\win\\*.* with subdirectories\n"
    "ACB p awin  -protection awin.acb->awin.acp,   ACB c awin -testing awin.acp\n"
    "ACB bf512pKVARK wrc c:\\win\\*.rc -packing only files *.rc from catalogue WIN in\n"
    "multivolume archive (512Kb) with setting of protection mode with password=KVARK\n"
    "ACB cKVARK wrc -testing and correcting of archive wrc.acp\n"
    "ACB dKVARK wrc -deprotected wrc.acp->wrc.acb\n"
    "ACB rKVARK wrc -restore all data from wrc.acp in the current catalogue\n"
    "ACB lKVARK wrc -contents of wrc.acp   Note: After r-operation wrc.acp->wrc.acb\n"
    "If you think that work on improving the algorithm of associative\n"
    "coding should be continued, transfer US$ 50 on the account:\n"
    "        S.W.I.F.T: ABKZKZKX, AT YR ALMATY BRANCH ACCOUNT 015117018\n"
    "                press any key to continue ......";
unsigned int acb_seed_v117_code_len = 1745;
/* decoded: +0 u32 tpl_weights[6] (== v108b initial_tpl_weights) = [270, 33, 11, 3, 2, 1],
 * the template-model initial frequencies (sum 320);
 * +24 76-byte message-string block -- the 1.13b block CUT inside " Time ":
 *      +24 " Data size= %-10u\n" (18)   +43 "ACB.EXE CRC Error !!!" (21)
 *      +65 "Code size= %u  Ratio = %u%% " (28)
 *      +94 " Time " (6, NO terminator: the seed ends here) */
static const struct __attribute__((packed)) {
    unsigned int tpl_weights[6];   /* the 6 template-model initial frequencies */
    char data_size[19];            /* " Data size= %-10u\n" */
    char crc_error[22];            /* "ACB.EXE CRC Error !!!" */
    char code_size[29];            /* "Code size= %u  Ratio = %u%% " */
    char time_cut[6];              /* " Time " -- the seed stops INSIDE the last
                                    * string; no NUL lives here in the native */
} acb_seed_v117_config = {
    {270, 33, 11, 3, 2, 1},
    " Data size= %-10u\n",
    "ACB.EXE CRC Error !!!",
    "Code size= %u  Ratio = %u%% ",
    {' ', 'T', 'i', 'm', 'e', ' '}
};
unsigned int acb_seed_v117_config_len = 100;
