## Formats
Name | Extension(s) | Sample(s) | URLs | Extractor(s) | Comment
---- | ------------ | --------- | ---- | ------------ | -------
Web Archive ARC | .arc | ? | http://fileformats.archiveteam.org/wiki/ARC_(Internet_Archive)<br>https://archive.org/web/researcher/ArcFileFormat.php | https://github.com/ikreymer/webarchiveplayer |
Astrotite | ? | ? | http://fileformats.archiveteam.org/wiki/Astrotite | http://download.cnet.com/Astrotite-200X-and-AstroA2P/3000-2250_4-75064900.html |
B6Z | .b6z | ? | http://fileformats.archiveteam.org/wiki/B6Z | https://web.archive.org/web/20250906002136/http://b6zip.com/ |
SSB DT | ? | SSB Wii U/3DS | ? | https://github.com/Sammi-Husky/Sm4sh-Tools |
SSBU Arc 5.0.0 > v > 1.0.0 | .arc | SSBU | ? | https://github.com/jam1garner/smash-arc/blob/master/src/lookups.rs#L385<br>https://github.com/jam1garner/smash-arc/blob/master/src/arc_file.rs#L31<br>https://github.com/ultimate-research/UltimateModManager/blob/master/source/arcReader.h#L172<br>https://github.com/ultimate-research/UltimateModManager/blob/master/include/arcStructs.h#L218<br>https://github.com/Ploaj/ArcCross/blob/master/ArcCross/ARC.cs | needs custom
Playdate Container | ? | ? | ? | https://github.com/rarenight/pdx-decrypt/blob/main/pdx-decrypt.py | detected
Denuvo | .exe | https://store.steampowered.com/curator/26095454-Denuvo-Watch/ | ? | hypervisor? | detected
Crinkler | .exe | https://github.com/InkboxSoftware/smallEXE | https://github.com/runestubbe/Crinkler | https://github.com/runestubbe/Crinkler/blob/master/source/Crinkler/Crinkler.cpp#L485 | detected
d0lLZ 3 | .dol | ? | https://wiibrew.org/wiki/Dollz | https://wiibrew.org/w/images/e/ef/Dollz3.zip | detected
VMProtect | .exe | ? | ? | ? | detected
Atomik Cruncher | ? | ? | ? | http://aminet.net/package/util/pack/xfdmaster | detected
Encrypted Rclone Config | .conf | ARMGDDN | https://github.com/rclone/rclone/blob/847734d421d219f1b12b144fcb0d08a6556e1485/fs/config/obscure/obscure.go#L19<br>https://github.com/rclone/rclone/blob/847734d421d219f1b12b144fcb0d08a6556e1485/fs/config/crypt.go#L74 | ? | detected
The Binding of Isaac Resource | ? | TBOI(Re) | ? | ? | detected
Atari Masterpieces VPXH | ? | Atari Masterpieces | ? | ? | detected
Metroid Prime 4 Save | ? | MP4 | ? | ? | detected
HMM Encrypted Snapshot | ? | ? | https://github.com/thesupersonic16/HedgeModManager | https://github.com/thesupersonic16/HedgeModManager/blob/rewrite/HedgeModManager/CLI/Commands/CliCommandDecrypt.cs<br>https://github.com/thesupersonic16/HedgeModManager/blob/rewrite/HedgeModManager/CryptoProvider.cs#L76 | detected, needs private key
UltraCompressor 2 | .uc2 | ? | ? | ? | detected
ELI 5750 | ? | ? | ? | ? | detected
Transformers: Devastation BXM | .bxm | Transformers: Devastation | ? | ? | detected, json like
Gateshark2NTR Plugin | .plg | https://gbatemp.net/threads/yokai-watch-3-ntr-plug-in.525593/<br>https://gbatemp.net/threads/release-gateshark2ntr.436504/post-9252959 | https://gbatemp.net/threads/release-gateshark2ntr.436504/ | ? | detected
PlayStation Encrypted File | .pfenc | PlayStation PC ports -> uds/\<store\>/uds00.ucp/* | ? | ? | detected, encrypted, no block size
PlayStation 5 SELF | * | https://www.playstation.com/en-us/support/hardware/ps5/system-software/ | ? | https://github.com/zecoxao/PS5FTP/blob/master/source/ftps4.c | detected
PlayStation 4 SELF | * | https://www.playstation.com/en-us/support/hardware/ps4/system-software/ | ? | https://github.com/zecoxao/PS5FTP/blob/master/source/ftps4.c | detected
SecuROM | .exe | https://archive.org/download/The_Great_Escape_USA | ? | https://www.cdmediaworld.com/hardware/cdrom/cd_utils_8.shtml#UnSecuromNT | detected
Warp | .exe | ? | https://github.com/dgiagio/warp | ? |
Pixar USD Crate | .usd .usdc | RTX Remix | https://openusd.org/ | https://openusd.org/release/toolset.html#usdcat | detected
CD-i Realtime File | .rti .rtf .rtr | CD-i games | [interview](#cd-i-rtf-dev-interview)<br>http://www.icdia.co.uk/docs/cdi_may94_r2.pdf<br>http://www.icdia.co.uk/sw_disc/index.html | https://github.com/ogarvey/OGLibCD-iRS |
Camelot ARC | ` ` | Mario Golf Super Rush | https://x.com/_Ninji/status/1408533891976204292 | ? | detected
GameZ Asset Archive | .zbd | https://discmaster.textfiles.com/search?format=gameZAssetsArchive&dedup=dedup | ? | ? | detected
GameZ Interpreter Script | .zbd | https://discmaster.textfiles.com/search?format=gameZInterpreterScript&dedup=dedup | ? | ? | detected
Forza ZIP | .zip | Forza | ? | https://github.com/Doliman100/ForzaTech-crypto-tool | regular zip + custom compression/encryption type, implemented but untested (also missing keys for new versions of FH5 & any for FH6)
Seal Online EDT | .edt | Seal Online | ? | https://reshax.com/topic/161-old-mmorpg-file-encryption/?&_rid=15412#findComment-715 | detected
NetEase Minecraft Bedrock Encrypted File | * | https://reshax.com/topic/19163-netease-minecraft-bedrock-decrypt-resource-and-behavior-packs/?_rid=15412 | ? | ? | detected, some sort of xor
Slayer Engine PAK | .pak | Buffy the Vampire Slayer<br>The Da Vinci Code | https://web.archive.org/web/20210301062500/http://wiki.xentax.com/index.php/Slayer_Engine_PAK<br>https://github.com/XeNTaXBackup/XeNTaXBackup.github.io/blob/2c6074a1bcb085e77f527fcf620620a4ee1e76da/markdown/The%20Da%20Vinci%20Code%20-%20PAK%20files_23435.md#post-7 | https://aluigi.altervista.org/bms/buffy_2002_pak.bms |
Amiga PFS Hard Disk Image | .adf | https://sembiance.com/fileFormatSamples/archive/amigaHardDiskPFS/ | ? | https://github.com/Sembiance/dexvert/tree/master/bin/vibeExtract/amigaHardDiskPFS | detected
Asymetrix Toolbook | .tbk | https://sembiance.com/fileFormatSamples/other/asymetrixToolbook/ | http://fileformats.archiveteam.org/wiki/Asymetrix_Toolbook | https://github.com/Sembiance/dexvert/tree/master/bin/vibeExtract/asymetrixToolbook | detected
WinUpack Dwing | .exe | https://discmaster.textfiles.com/view/41962/VIOLET.dvd2011.iso/tools/Sources/_Sources%202007.rar/DXbot/secure.RES/Dllfile/Secure/1049.exe | ? | ? | detected
FI Installer | .exe | https://www.sac.sk/download/pack/djar95.zip<br>http://www.edicomex.com.mx/demo/setup.exe | ? | ? | detected, lzpunz2.dll=zip/deflate
DJarchive/DJcomp | .dja .djc .eja | https://discmaster.textfiles.com/search?format=djarcArchive | ? | ? | detected, DJarchive extracted without compression (DJcomp)
Colorado Memory System Package | .cmp | https://discmaster.textfiles.com/search?format=coloradoMemorySystemPackage&dedup=dedup | ? | https://discmaster.textfiles.com/browse/556/Experimental%20BBS%20Explossion%20III.iso/windows/cbwlite.zip/INSTALL.EXE | detected, LZSS @ 1010:0698, parent @ 1010:07d1
Hydrate H2O Dry | .dry | https://discmaster.textfiles.com/search?format=dryArchiveData&dedup=dedup | ? | https://discmaster.textfiles.com/view/34777/prog125_128.zip/prog125_128/PROG_127/C&B-B324.ZIP/HYDRATE.DLL | detected
LG Encrypted EPK | .epk | https://www.lg.com/us/support/product/lg-OLED83B6GUA.AUS?tab=1 | ? | https://github.com/openlgtv/epk2extract | detected

## Other Todos
- \# `<package>` = pypi package
- Unreal ZenLoader: ZenTool -> [retoc](https://github.com/trumank/retoc)
- RE Engine PAK: ree.unpacker -> Custom
- lib/crypto.py:crc_hash KBKDF HMAC/CMAC https://cryptography.io/en/latest/hazmat/primitives/key-derivation-functions/#kbkdf
- lib/crypto.py:crc_hash non pure python blake
- Themida: mal_unpack -> https://github.com/Hendi48/Magicmida/issues/60 or https://github.com/TopSoftdeveloper/UnpackThemida/issues/3
- lib/crypto.py:decrypt XSalsa20
- lib/crypto.py:crc_hash XSalsa20-Poly1305
- lib/crypto.py:crc_hash non xpg4 Tru64 cksum
- lib/crypto.py:crc_hash SipHash-4-8
- lib/crypto.py:crc_hash GOST (russian stuff)
- lib/crypto.py:crc_hash RIPEMD-128/256/320
- lib/crypto.py:decrypt non pure python Rijndael
- lib/crypto.py:crc_hash non pure python MD6
- lib/crypto.py:crc_hash non pure python t1ha (`t1ha` & `pyhash` are broken)
- lib/crypto.py:crc_hash wyhash (`wyhash` is broken)
- lib/crypto.py:crc_hash SHA-3 Finalists Grøstl & Skein
- lib/crypto.py:crc_hash SHA-0

### CD-i RTF dev interview:
> Q: what is a .rtr file?
>
> A:
> The .rtr format is different from the rtf, it's basically a "script" to build an rtf and will not be found on any disc (although the extension .rtr is sometimes used, but the format will be rtf).<br>
> Try the rfd tool in MAC/TOOLS/rfd on the CDISC4 disc, the rfd.doc file talks about rtr files (you can open the disc image with IsoBuster).<br>
> There's also something called rrb which seems to be something similar. Never used either of those, we built our disc images using "master" and rtf files using "green" or "master -g" (which takes the same syntax), and these use textual script files (description is somewhere on ICDIA as well).

> Q: does the rtf format have any standards at all for file separation or is it completely up to the developers and whatever scripts they made? And if so, is there maybe some common/standard script?
> 
> A:
> Rtf is basically just raw disc sectors so only the green book restrictions apply, and for custom data formats you’re on your own. I do not think there is a standard script, we at least didn’t use one. There might be be some studio-specific common formats, e.g. the “blocks” format used by SPC, but those are invariably very flexible (otherwise they could not be “common”).<br>
> Green book suggests placing different “subfiles” in different channels within a record (terminated by an EOR bit in the submode byte), using the TRG bit for triggers and using the coding byte to indicate the data type. However, except for real-time played audio the coding byte is completely ignored by the system so developers often played games with it or didn’t properly set it. The submode, on the other hand, specifies actual behavior so is normally set correctly.
