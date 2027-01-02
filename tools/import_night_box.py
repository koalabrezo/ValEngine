"""Convert the user-supplied rigged GLB to the local ValEngine mesh and texture layout.
Windows, Python 3 + NumPy. Source and converted assets stay out of the repository.
"""
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import numpy as np


def convert(source, dest):
    raw = source.read_bytes()
    magic, version, length, n, chunk = struct.unpack_from('<4sIII4s', raw)
    if (magic, version, length, chunk) != (b'glTF', 2, len(raw), b'JSON') or raw[24+n:28+n] != b'BIN\0':
        raise ValueError('Expected a binary glTF 2.0')
    meta = json.loads(raw[20:20+n])
    buf = memoryview(raw)[28+n:]
    def view(index):
        v = meta['bufferViews'][index]
        off = v.get('byteOffset', 0)
        return buf[off:off+v['byteLength']], v
    def read(index):
        a = meta['accessors'][index]
        block, v = view(a['bufferView'])
        nc = {'VEC3':3,'VEC4':4,'VEC2':2,'SCALAR':1,'MAT4':16}[a['type']]
        typ = np.dtype({5126:'<f4',5123:'<u2',5121:'u1',5125:'<u4'}[a['componentType']])
        return np.ndarray((a['count'],nc),typ,buffer=block,offset=a.get('byteOffset',0),
                          strides=(v.get('byteStride',typ.itemsize*nc),typ.itemsize))
    skin = meta['skins'][0]
    names = [meta['nodes'][i]['name'] for i in skin['joints']]
    top, base = names.index('BoxTop_00'), names.index('Box_01')
    primitive, = meta['meshes'][0]['primitives']
    attrs = {k: read(v) for k,v in primitive['attributes'].items()}
    ids = read(primitive['indices']).astype('<u4')
    joints = attrs['JOINTS_0'][:,0]
    if not np.all(attrs['WEIGHTS_0'][:,0] == 1) or set(joints) != {top,base} or ids.max() >= len(joints):
        raise ValueError('Expected the two rigid parts of the mystery box')
    # Right-handed Y-up to Z-up. The supplied inverse bind locates the lid hinge.
    points = attrs['POSITION']
    hinge = np.linalg.inv(read(skin['inverseBindMatrices'])[top].reshape(4,4))[3,:3]
    origin = np.array([0,points[:,1].min(),0])
    def axes(p):
        return p[..., [0,2,1]]*[1,-1,1]
    scale = 23.8
    vertices = np.zeros(len(joints),dtype=[('p','<3f'),('n','<3f'),('uv','<2f'),('o','4u1'),('w','<4f')])
    vertices['p'] = axes(points-origin)*scale
    vertices['n'] = axes(attrs['NORMAL'])
    vertices['uv'] = attrs['TEXCOORD_0']
    vertices['o'][:,0] = joints==top
    vertices['w'][:,0] = 1
    material = meta['materials'][primitive['material']]
    pbr = material['pbrMetallicRoughness']
    slots = [pbr['baseColorTexture'],material['normalTexture'],pbr['metallicRoughnessTexture']]
    with tempfile.TemporaryDirectory() as folder:
        root = Path(folder)
        for i,slot in enumerate(slots):
            img = meta['images'][meta['textures'][slot['index']]['source']]
            if img['mimeType'] != 'image/png':
                raise ValueError('Expected embedded PNG textures')
            (root/f'{i}.png').write_bytes(view(img['bufferView'])[0])
        subprocess.run(['powershell.exe','-NoProfile','-NonInteractive','-Command',"""
$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.Drawing
foreach ($i in 0..2) {
    $bmp = [Drawing.Bitmap]::FromFile((Resolve-Path "$i.png").Path)
    $rect = [Drawing.Rectangle]::new(0,0,$bmp.Width,$bmp.Height)
    $pixels = $bmp.LockBits($rect,'ReadOnly','Format32bppArgb')
    $bytes = [byte[]]::new($pixels.Stride * $pixels.Height)
    [Runtime.InteropServices.Marshal]::Copy($pixels.Scan0,$bytes,0,$bytes.Length)
    $bmp.UnlockBits($pixels)
    $bmp.Dispose()
    [IO.File]::WriteAllBytes((Join-Path $PWD "$i.raw"),$bytes)
}
"""], cwd=root,check=True)
        with dest.open('wb') as out:
            def pack(fmt,*args):
                out.write(struct.pack('<'+fmt,*args))
            pack('4s3fi',b'NFB1',*axes(hinge-origin)*scale,3)
            for i in range(3):
                w,h = struct.unpack_from('>2I',(root/f'{i}.png').read_bytes(),16)
                tex = np.fromfile(root/f'{i}.raw','u1').reshape(h,w,4)
                if i==2:  # glTF stores metallic in blue and roughness in green
                    tex = tex[:,:,[2,1,0,3]]
                pack('6i',87,i==0,w,h,1,tex.nbytes)
                out.write(tex.tobytes())
            pack('6i3f4i8f',1,0,1,0,1,2,1,1,1,-1,-1,-1,0,*([0]*8))
            pack('i',2)
            for name in (b'Body',b'Lid'):
                pack('i',len(name))
                out.write(name)
                pack('i10f16f',-1,0,0,0,1,0,0,0,1,1,1,*np.eye(4).ravel())
            pack('3i',len(vertices),len(ids),1)
            out.write(vertices.tobytes())
            out.write(bytes(64*len(vertices)))
            out.write(ids.tobytes())
            pack('3i',0,0,len(ids))
    print(len(vertices),'vertices,',len(ids)//3,'triangles, hinge', axes(hinge-origin)*scale)


if __name__ == '__main__':
    convert(Path(sys.argv[1]),Path(sys.argv[2]))
