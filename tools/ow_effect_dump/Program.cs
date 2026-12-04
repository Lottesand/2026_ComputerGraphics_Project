// 원작 오버워치 효과 정의(08F)를 게임 설치본에서 직접 꺼내 시간표로 찍는다. DataTool 은 효과 정의를 파일로 쓰지 않는다 (ABILITIES.md "원작 이펙트").
// 실행 (ext/overtools 에서, 키링을 찾도록): dotnet run --project ../../tools/ow_effect_dump -- <출력 폴더> <DataTool 원본 추출 폴더> <애니 인덱스hex | e:효과 인덱스hex ...>
// 예: dotnet run --project ../../tools/ow_effect_dump -- ../../out/ow_genji_fx_raw ../../out/ow_genji_rawfx 1257 125A 350F e:2862
using System; using System.IO; using System.Linq; using System.Reflection; using System.Collections.Generic;
using TACTLib.Client; using TACTLib.Client.HandlerArgs; using TACTLib.Core.Product.Tank; using TankLib; using TankLib.Chunks;
// 사용: owdump <출력폴더> <rawfx 폴더> <애니 인덱스hex...> : 애니가 가리키는 효과(08F)를 꺼내 저장하고 시간표를 찍는다
var outDir = args[0]; Directory.CreateDirectory(outDir);
var raw = args[1];
var client = new ClientHandler(@"C:\Nexon\Overwatch", new ClientCreateArgs { SpeechLanguage = "enUS", TextLanguage = "enUS", HandlerArgs = new ClientCreateArgs_Tank { CacheAPM = false, ManifestRegion = ClientCreateArgs_Tank.REGION_KR } });
var tank = (ProductHandler_Tank)client.ProductHandler;
string G(ulong g) => g == 0 ? "-" : $"{teResourceGUID.Index(g):X}.{teResourceGUID.Type(g):X3}";
string V(object o) => o is teResourceGUID g ? G(g.GUID) : o?.ToString();
var seen = new HashSet<ulong>();
void Effect(ulong guid, string label, int depth) {
    if (!seen.Add(guid)) return;
    using var s = tank.OpenFile(guid);
    if (s == null) { Console.WriteLine($"{new string(' ', depth*2)}{label} {G(guid)} (없음)"); return; }
    var ms = new MemoryStream(); s.CopyTo(ms); File.WriteAllBytes(Path.Combine(outDir, G(guid)), ms.ToArray()); ms.Position = 0;
    Console.WriteLine($"{new string(' ', depth*2)}== {label} {G(guid)} {ms.Length}B");
    var cd = new teChunkedData(ms);
    teEffectChunkComponent last = null;
    var subs = new List<(ulong, string)>();
    foreach (var c in cd.Chunks) {
        if (c is teEffectChunkComponent comp) { last = comp; continue; }
        if (c == null) continue;
        var hdr = c.GetType().GetField("Header")?.GetValue(c);
        var desc = hdr == null ? "" : string.Join(" ", hdr.GetType().GetFields().Select(f => f.Name + "=" + V(f.GetValue(hdr))));
        var time = last == null ? "" : $"t={last.StartTime:0.###} dur={last.Duration:0.###} hp={V(last.Header.Hardpoint)}";
        Console.WriteLine($"{new string(' ', depth*2)}  {c.GetType().Name.Replace("teEffectComponent","").Replace("teEffect","")} {time} {desc}");
        if (c is teEffectComponentEffect e) subs.Add((((teResourceGUID)e.Header.GetType().GetField("Effect").GetValue(e.Header)).GUID, "sub"));
        if (c is teEffectComponentEntity en) subs.Add((en.Header.Entity.GUID, "entity"));
        last = null;
    }
    foreach (var (g, l) in subs) if (teResourceGUID.Type(g) == 0x08F && depth < 2) Effect(g, l, depth + 1);
}
foreach (var a in args.Skip(2)) {
    if (a.StartsWith("e:")) { var ix = Convert.ToUInt64(a[2..], 16); var g = tank.m_assets.Keys.FirstOrDefault(k => teResourceGUID.Index(k) == ix && teResourceGUID.Type(k) == 0x08F); Console.WriteLine($"######## effect {a[2..]}"); if (g != 0) Effect(g, "effect", 0); continue; }
    var f = Directory.GetFiles(raw, $"*{a.PadLeft(12, '0')}.006", SearchOption.AllDirectories).FirstOrDefault();
    if (f == null) { Console.WriteLine($"anim {a} 없음"); continue; }
    using var s = File.OpenRead(f); var an = new teAnimation(s);
    Console.WriteLine($"######## anim {a} ({Path.GetFileName(Path.GetDirectoryName(Path.GetDirectoryName(Path.GetDirectoryName(Path.GetDirectoryName(f)))))}) dur={an.Header.Duration:0.###}");
    if (an.Header.Effect.GUID != 0) Effect(an.Header.Effect.GUID, "effect", 0);
}
