# Third-party software

ValEngine is under the [GNU GPL 3.0](LICENSE). It uses the software below, each under its own license. The texts are in
`third_party/licenses` (`licenses` in a release).

| Software | License | Used for |
| --- | --- | --- |
| [CUE4Parse](https://github.com/FabianFG/CUE4Parse), with the changes of `third_party/cue4parse.patch` | Apache 2.0 | reading the packages |
| [Animation Compression Library](https://github.com/nfrechette/acl) and [RTM](https://github.com/nfrechette/rtm) | MIT | animations |
| [Dear ImGui](https://github.com/ocornut/imgui) | MIT | input and triangles of the interface |
| [ww2ogg](https://github.com/hcs64/ww2ogg), only its codebooks | BSD 3-Clause | sounds |
| [NVorbis](https://github.com/NVorbis/NVorbis) | MIT | sounds |
| [DXMT](https://github.com/utmapp/dxmt), with the changes of `mac/dxmt.patch` (only on the Mac) | LGPL 2.1 or later | Direct3D 11 over Metal |
| [directx-native](https://github.com/osy/directx-native), inside DXMT (only on the Mac) | Apache 2.0 | headers of Direct3D |
| [LLVM 15](https://github.com/llvm/llvm-project), inside DXMT (only on the Mac) | Apache 2.0 with LLVM exceptions | programs of the graphics |
| [vkd3d-shader](https://gitlab.winehq.org/wine/vkd3d) 2.2, with the changes of `mac/vkd3d.patch` (only on the Mac) | LGPL 2.1 or later | programs of the graphics |
| [.NET](https://github.com/dotnet/runtime), inside the releases | MIT | running the extractor |

CUE4Parse brings these, all in the releases:

- MIT: Berrysoft.XXTea, BouncyCastle.Cryptography, CommunityToolkit.HighPerformance, FixedMathSharp, Fmod5Sharp, GenericReader, IndexRange,
  Infrablack.UE4Config, K4os.Compression.LZ4, K4os.Hash.xxHash, LZMA-SDK, MemoryPack, Microsoft.Bcl.Memory, NAudio.Core, Newtonsoft.Json,
  OffiUtils, OggVorbisEncoder, Oodle.NET, OodleSharp, SubstreamSharp, System.IO.Hashing, System.Numerics.Tensors, VGAudio, Zlib-ng.NET, ZstdSharp.Port
- Apache 2.0: Serilog, Serilog.Sinks.Console
- BSD 2-Clause: Blake3
