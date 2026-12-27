import sys,os
sys.path.append(os.getcwd())

from lib.dldb import DLDB
db = DLDB()
import time
from sys import argv
from lib.crypto import crc_hash,HASHTS,uxx

BL = {
    'haval','haval128','haval160','haval192','haval224','haval256','crc8_atm','crc8p','crc8_i432_1','crc8_gsm','crc8_j1850','crc8_maxim','crc8','crc16_kemit', # aliases
        'crc16_ibm_sdlc','crc16_iso_hdlc','crc16_zmodem','crc16_acorn','crc16_aug_ccitt','crc16_ccitt_false','crc16_pokends','crc16_arinc','crc16_icode','crc16_darc',
        'crc16_ccitt_true','crc16_epc','crc16_opensafety','crc16c3','crc16f5','crc16_wg77_1','crc16_ibm','crc16_arc','crc16_lha','crc16_maxim','crc16_buypass','crc16',
        'crc16_verifone','crc24_flexray','crc24_lte','crc24','crc32_ieee','crc32b','crc32_iso','crc32_pkzip','crc32_adccp','crc32_xz','crc32_iso_hdlc','crc32_v42',
        'crc32_aal5','crc32_dect_b','crc32a','crc32_castagnoli','crc32_iscsi','crc32_interlaken','crc32_nvme','crc32_base91_c','crc32_koopman','crc32_aixm','cksum',
        'crc32_base94','crc32_base94_d','crc40','crc48','crc56','crc64','crc64_go_ecma','crc64_ecma_182','bkdr','bkdr32_ltr','bkdr_ltr','aststrsum','bkdr64_ltr',
        'cksum_minix','bkdr_rtl','sdbm_ltr','djb2_ltr','djb2a_ltr','dek_ltr','tsh','xor','tiger','tiger_128','tiger_160','tiger_192','tiger2','lsh256','lsh512',
        'tuplehash','sha160','tru64_cksum',
    'ascon_hasha','ascon_hasha_le','ascon_hash_le','ascon_hash','ascon_hasha_be','ascon_hash_be','blake224','blake256','blake384','blake512', # really slow, pure python
    'mdc2', # pretty slow, python based
}

if len(argv) == 2 and argv[1].isdigit() and not os.path.exists(argv[1]):
    s = int(argv[1])
    hshs = [x for x in HASHTS if HASHTS[x] == s]
    print('\n'.join(sorted(hshs)))
    sys.exit()
if len(argv) == 3:
    if argv[2].isdigit():
        s = int(argv[2])
        hshs = [x for x in HASHTS if x not in BL and HASHTS[x] == s]
        if not hshs: raise ValueError
    else: hshs = [argv[2]]
else:
    hshs = [x for x in HASHTS if x not in BL]
    # init 3rd party modules
    import hashlib,xxhash,gxhash,tigerhash,zlib,mmh3,siphash24,spookyhash,cityhash,farmhash,highwayhash,metrohash,blake3,whirlpool
    from Crypto.Cipher import DES
    from Crypto.Util.strxor import strxor as xor
    from Crypto.Hash import MD2,MD4,AsconHash256,keccak,TupleHash128,TupleHash256

i = argv[1]
if i[:1] == '*':
    i = i[1:]
    print('Input:',i)
    i = i.encode('latin1')
elif i[:1] == ':':
    i = bytes.fromhex(i[1:])
    print('Input:',i.hex(' ').upper())
elif i[:1] == '>':
    import ast
    i = ast.literal_eval('b"""' + i[1:] + '"""')
    print('Input:',repr(i)[2:-1])
else:
    print('Input:',i)
    i = open(i,'rb').read()

uxx() # init C backend
DN = set()
cs = []
for x in hshs:
    if x in HASHTS:
        st = time.perf_counter()
        crc = crc_hash(i,x)
        t = time.perf_counter() - st
        sz = HASHTS[x]
    else:
        st = time.perf_counter()
        crc = crc_hash(i,x,bytes=True)
        t = time.perf_counter() - st
        sz = len(crc)
        crc = int.from_bytes(crc,'big')
    if (sz,crc) in DN: continue
    DN.add((sz,crc))
    cs.append((x,sz,crc,t))

mx = max([len(x) for x in hshs])
cs.sort(key=lambda x:(x[1],x[2]))
# cs.sort(key=lambda x:x[3])
for x,sz,crc,t in cs:
    if crc.bit_length() > sz * 8: print(x,crc)
    print(f'{x.ljust(mx)} | {crc:0{sz*2}X} ({t:.5f}s)')
