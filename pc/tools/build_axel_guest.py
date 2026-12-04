"""Stage the dedicated Windows Versus Axel body, chakram and combat motion banks."""
import argparse
from pathlib import Path
import struct
import tempfile
from zipfile import ZipFile

from retarget_axel_guest import COMBO_SLOTS, GUARD_SLOT, bake


def directory(bar):
    if len(bar) < 16 or bar[:4] != b'BAR\x01':
        raise ValueError('Invalid KH2 archive')
    count, = struct.unpack_from('<I',bar,4)
    if count > (len(bar) - 16) // 16:
        raise ValueError('Invalid KH2 archive')
    rows = list(struct.iter_unpack('<HH4sII',bar[16:16+16*count]))
    if any(n and (o<16+16*count or o+n>len(bar)) for _,_,_,o,n in rows):
        raise ValueError('Invalid KH2 archive')
    return rows


def get(bar,index):
    _,_,_,pos,size = directory(bar)[index]
    return bar[pos:pos+size]


def replace(bar, changes):
    rows = directory(bar)
    result = bytearray(bar[:16+16*len(rows)])
    reused = {}
    for i,(kind,link,name,pos,size) in enumerate(rows):
        if not size and i not in changes:
            continue
        if i in changes or (pos,size) not in reused:
            result.extend(bytes(-len(result)%128))
            offset = len(result)
            payload = changes[i] if i in changes else bar[pos:pos+size]
            result.extend(payload)
            if i not in changes:
                reused[pos,size] = offset
            size = len(payload)
        else:
            offset = reused[pos,size]
        struct.pack_into('<HH4sII',result,16+16*i,kind,0 if i in changes else link,name,offset,size)
    return result


def events(data):
    ranges, frames, split = struct.unpack_from('<BBH',data)
    pos = 4
    out = [[],[]]
    for i,(count,fmt) in enumerate(((ranges,'<hhBB'),(frames,'<hBB'))):
        if i and pos!=split:
            raise ValueError('Invalid motion event offset')
        for _ in range(count):
            *times,op,n = struct.unpack_from(fmt,data,pos)
            pos += struct.calcsize(fmt)
            args = struct.unpack_from('<'+'h'*n,data,pos)
            pos += 2*n
            out[i].append((times,op,args))
    return out


def combo_events(guest,campaign,old_ticks,new_ticks):
    old, new = events(guest), events(campaign)
    # Keep companion action cues on the same phase and use the campaign hit windows verbatim.
    hits = {10,33}
    ranges = [([round(t*new_ticks/old_ticks) if t>=0 else t for t in ts],op,args)
              for ts,op,args in old[0] if op not in hits]
    ranges.extend(row for row in new[0] if row[1] in hits)
    frames = [([round(t*new_ticks/old_ticks)],op,args) for (t,),op,args in old[1]]
    return encode_events(ranges, frames)


def encode_events(ranges, frames):
    result = bytearray(4)
    for ts,op,args in ranges:
        result.extend(struct.pack('<hhBB'+'h'*len(args),*ts,op,len(args),*args))
    struct.pack_into('<BBH',result,0,len(ranges),len(frames),len(result))
    for ts,op,args in frames:
        result.extend(struct.pack('<hBB'+'h'*len(args),*ts,op,len(args),*args))
    return result


def retime_finisher(body, disc):
    _, _, _, clip_offset, _ = directory(body)[206]
    clip = get(body, 206)
    _, _, _, trigger_offset, trigger_size = next(row for row in directory(clip) if row[0] == 16)
    offset = clip_offset + trigger_offset
    ranges, frames = events(body[offset:offset + trigger_size])
    disc_clip = get(disc, 206)
    disc_trigger = next(i for i, row in enumerate(directory(disc_clip)) if row[0] == 16)
    disc_ranges, _ = events(get(disc_clip, disc_trigger))
    [hit_end] = [end for (_, end), op, args in disc_ranges if (op, args) == (10, (435, 1))]
    [hold] = [i for i, (times, op, args) in enumerate(ranges)
              if op == 3 and args == (0,) and times in ([0, 53], [0, hit_end])]
    # The action must stay airborne until the disc's authored collision window ends.
    ranges[hold][0][1] = hit_end
    encoded = encode_events(ranges, frames)
    if len(encoded) != trigger_size:
        raise ValueError('Unexpected Axel finisher trigger size')
    return body[:offset] + encoded + body[offset + trigger_size:]


# Body animation frame, object voice cue. The weapon retains its own sound effects.
COMBAT_CALLS = {201: (7, 3), 203: (35, 10), 204: (3, 5), 206: (36, 12)}


def add_combat_call(data, slot, calls=COMBAT_CALLS):
    if slot not in calls:
        return data
    frame, cue = calls[slot]
    _, points = events(data)
    pos = struct.unpack_from('<H', data, 2)[0]
    for (tick,), _, args in points:
        if tick >= frame:
            break
        pos += 4 + 2 * len(args)
    result = bytearray(data)
    result[1] += 1
    result[pos:pos] = struct.pack('<hBBhh', frame, 13, 2, cue, 0)
    return result


# The object cue path is embedded in the companion audio BAR.
AXEL_VOICE = 'remastered/obj/MP_AXEL_RTN.a.us/voice/battle/us/xion'
CAMPAIGN_VOICE = 'dll/rmc/looks/axel/voice/us/battle/tt0_sora.win32.scd'
# Match short reactions and attack calls to the original companion cue order.
VOICE_CLIPS = (12, 4, 6, 7, 5, 8, 3, 1, 2, 9, 11, 25, 13, 6, 15, 14, 24, 9, 4, 7)


def companion_voice(guest, campaign):
    def table(data, expected):
        if len(data) < 64 or data[:8] != b'SEDBSSCF':
            raise ValueError('Missing SCD header')
        count, = struct.unpack_from('<H', data, 52)
        pos, = struct.unpack_from('<I', data, 60)
        if count != expected or pos + count * 4 > len(data):
            raise ValueError('Unexpected SCD recording table')
        offsets = struct.unpack_from(f'<{count}I', data, pos)
        if min(offsets) < pos + count * 4 or max(offsets) + 32 > len(data):
            raise ValueError('Invalid SCD recording offset')
        return pos, offsets

    table_pos, old = table(guest, len(VOICE_CLIPS))
    _, donor = table(campaign, 32)
    result = bytearray(guest[:min(old)])
    for index, number in enumerate(VOICE_CLIPS):
        start = donor[number - 1]
        size, channels, rate, codec, _, _, extra, aux = struct.unpack_from('<8I', campaign, start)
        end = start + 32 + extra + size
        if (channels, rate, codec, aux) != (1, 48000, 6, 0) or end > len(campaign):
            raise ValueError(f'Unexpected Axel recording {number}')
        struct.pack_into('<I', result, table_pos + index * 4, len(result))
        result.extend(campaign[start:end])
        result.extend(bytes(-len(result) % 16))
    struct.pack_into('<I', result, 16, len(result))
    return result


def stage(archive, output):
    with tempfile.TemporaryDirectory() as temp, ZipFile(archive) as z:
        tracks = Path(temp)
        bake(archive,tracks)
        overlay = z.read('dll/rmc/looks/axel/friends.bin')
        offsets = struct.unpack_from('<5I',overlay,32)
        obj = output/'obj'
        obj.mkdir(parents=True,exist_ok=True)
        for lane,original,alias,suffix in ((0,'N_PO010_RTN','MP_AXEL_RTN',''),(2,'N_PO010_SIT_RTN','MP_AXEL_DISC','-chakram')):
            bank = z.read('obj/'+original+'.mset')
            changes = {}
            for src,dst in COMBO_SLOTS:
                old = get(bank,dst)
                donor = get(overlay[offsets[lane]:offsets[lane+1]],src)
                member = {row[0]:i for i,row in enumerate(directory(old))}
                trigger = next(i for i,row in enumerate(directory(donor)) if row[0]==16)
                raw = (tracks/f'{dst}{suffix}.motion').read_bytes()
                before, = struct.unpack_from('<I',get(old,member[9]),164)
                after, = struct.unpack_from('<I',raw,176)
                cues = combo_events(get(old,member[16]),get(donor,trigger),before,after)
                if lane==0:
                    cues = add_combat_call(cues,dst)
                elif dst==201:
                    # A normal opener keeps the target close enough for the next swing.
                    ranges, frames = events(cues)
                    cues = encode_events([(ts,op,(158,1) if op==10 else args)
                                          for ts,op,args in ranges if op!=33],frames)
                changes[dst] = replace(old,{member[9]:raw, member[16]:cues})
            # Keep the stock moving ground link and finisher on the companion rig.
            for slot in (202, 203):
                clip = get(bank,slot)
                trigger = next(i for i,row in enumerate(directory(clip)) if row[0]==16)
                cues = get(clip,trigger)
                if lane==0:
                    cues = add_combat_call(cues,slot)
                else:
                    ranges, frames = events(cues)
                    cues = encode_events([(ts,op,(args[0],1) if op==10 else args)
                                          for ts,op,args in ranges],frames)
                changes[slot] = replace(clip,{trigger:cues})
            # Slot 215 is empty in the companion banks. Guard has no attack events.
            _, guard = GUARD_SLOT
            template = get(bank,201)
            members = {row[0]:i for i,row in enumerate(directory(template))}
            changes[guard] = replace(template,{
                members[9]: (tracks/f'{guard}{suffix}.motion').read_bytes(),
                members[16]: struct.pack('<BBH',0,0,4),
            })
            (obj/(alias+'.mset')).write_bytes(replace(bank,changes))
        body = obj/'MP_AXEL_RTN.mset'
        body.write_bytes(retime_finisher(body.read_bytes(), (obj/'MP_AXEL_DISC.mset').read_bytes()))
        voice = output / AXEL_VOICE
        voice.parent.mkdir(parents=True, exist_ok=True)
        voice.write_bytes(companion_voice(z.read('remastered/obj/N_PO010_RTN.a.us/voice/battle/us/xion'),
                                          z.read(CAMPAIGN_VOICE)))
        mesh = 'dll/rmc/looks/axel/weapons/chakram/obj/W_EX010.mdlx'
        (obj/'MP_AXEL_DISC.mdlx').write_bytes(z.read(mesh))
        (obj/'MP_AXEL_DISC.a.us').write_bytes(z.read('obj/N_PO010_SIT_RTN.a.us'))
        for name in z.namelist():
            if name.startswith('remastered/'+mesh+'/'):
                path = name.replace(mesh,'obj/MP_AXEL_DISC.mdlx',1)
            elif name.startswith('remastered/obj/N_PO010_SIT_RTN.a.us/'):
                path = name.replace('N_PO010_SIT_RTN','MP_AXEL_DISC',1)
            else:
                continue
            dest = output/path
            dest.parent.mkdir(parents=True,exist_ok=True)
            dest.write_bytes(z.read(name))


if __name__=='__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('archive',type=Path)
    parser.add_argument('output',type=Path)
    args = parser.parse_args()
    stage(args.archive,args.output)
