using CUE4Parse.FileProvider;
using CUE4Parse.UE4.Assets.Exports.Texture;
using CUE4Parse_Conversion;
using CUE4Parse_Conversion.Options;
using CUE4Parse_Conversion.Textures;

static class Export {
    // mesh: 패키지 안 메쉬를 glTF(+재질 텍스처 png) 로, tex: 텍스처를 png 로
    public static void Run(IFileProvider p, string mode, string path, string outDir) {
        Directory.CreateDirectory(outDir);
        var opt = new ExportOptions(meshFormat: EMeshFormat.Gltf2, textureFormat: ETextureFormat.Png, exportMaterials: true);
        var s = new ExportSession(null);
        foreach (var obj in p.LoadPackage(path).GetExports()) {
            Console.WriteLine($"{obj.ExportType} {obj.Name}");
            if (obj is CUE4Parse.UE4.Assets.Exports.SkeletalMesh.USkeletalMesh sk) {
                Console.WriteLine($"  props={obj.Properties.Count} {string.Join(",", obj.Properties.Select(q=>q.Name.Text))}");
                Console.WriteLine($"  lods={sk.LODModels?.Length} bones={sk.ReferenceSkeleton?.FinalRefBoneInfo?.Length} mats={sk.SkeletalMaterials?.Length} verts0={sk.LODModels?.FirstOrDefault()?.NumVertices} skel={sk.Skeleton}");
            }
            if (mode == "tex" && obj is UTexture t) {
                var c = TextureDecoder.Decode(t, opt, default);
                if (c != null) File.WriteAllBytes(Path.Combine(outDir, obj.Name + ".png"), TextureEncoder.Encode(c, opt, out _, default));
            } else if (mode == "mesh" && obj is CUE4Parse.UE4.Assets.Exports.SkeletalMesh.USkeletalMesh or CUE4Parse.UE4.Assets.Exports.StaticMesh.UStaticMesh or CUE4Parse.UE4.Assets.Exports.Animation.UAnimSequence) s.Add(obj);
        }
        if (mode == "mesh") foreach (var r in s.RunAsync(outDir, opt, null, default).GetAwaiter().GetResult()) Console.WriteLine("saved " + r);
    }
}
