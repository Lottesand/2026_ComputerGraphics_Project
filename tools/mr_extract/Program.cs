// 마블 라이벌즈 (UE5, IoStore) 에서 파일 목록·원본·메쉬·텍스처를 뽑는 작은 도구. CUE4Parse (FModel 엔진) 사용.
// dotnet run -- list <글자>            경로에 글자가 들어간 파일
// dotnet run -- raw <경로글자> <출력>   원본 그대로 (.bnk .wem 등)
// dotnet run -- mesh <패키지경로> <출력> glTF 로 (스켈레탈·스태틱)
// dotnet run -- tex <패키지경로> <출력>  png 로
// dotnet run -- json <패키지경로>         내보내기 JSON (stdout)
using CUE4Parse.Compression;
using CUE4Parse.MappingsProvider;
using CUE4Parse.Encryption.Aes;
using CUE4Parse.FileProvider;
using CUE4Parse.UE4.Objects.Core.Misc;
using CUE4Parse.UE4.Versions;

if (args[0] == "api") { System.Reflection.Assembly.Load("CUE4Parse"); System.Reflection.Assembly.Load("CUE4Parse-Conversion"); Api.Dump(args[1]); return; }
Serilog.Log.Logger = Serilog.ConsoleLoggerConfigurationExtensions.Console(new Serilog.LoggerConfiguration().MinimumLevel.Warning().WriteTo, standardErrorFromLevel: Serilog.Events.LogEventLevel.Verbose).CreateLogger(); // ()
var game = Environment.GetEnvironmentVariable("MR_PAKS") ?? @"G:\SteamLibrary\steamapps\common\MarvelRivals\MarvelGame\Marvel\Content\Paks";
// 메인 체크아웃의 ext/ (worktree 면 위로 올라가며 ext/vgmstream 이 있는 곳)
var ext = Environment.GetEnvironmentVariable("CUBE_EXT");
for (var d = new DirectoryInfo(AppContext.BaseDirectory); ext == null && d != null; d = d.Parent)
    if (Directory.Exists(Path.Combine(d.FullName, "ext", "vgmstream"))) ext = Path.Combine(d.FullName, "ext");
var oodle = Path.Combine(ext, "oo2core_9_win64.dll");
if (!File.Exists(oodle)) OodleHelper.DownloadOodleDll(ref oodle);
OodleHelper.Initialize(oodle);

var p = new DefaultFileProvider(game, SearchOption.TopDirectoryOnly, new VersionContainer(EGame.GAME_MarvelRivals));
p.Initialize();
Console.Error.WriteLine($"unloaded {p.UnloadedVfs.Count} required {p.RequiredKeys.Count}: {string.Join(",", p.RequiredKeys)}");
Console.Error.WriteLine("mounted " + p.SubmitKey(new FGuid(), new FAesKey("0x0C263D8C22DCB085894899C3A3796383E9BF9DE0CBFB08C9BF2DEF2E84F29D74")));
var key = new FAesKey("0x0C263D8C22DCB085894899C3A3796383E9BF9DE0CBFB08C9BF2DEF2E84F29D74");
if (args[0] == "vfs") { foreach (var v in p.UnloadedVfs.Take(6)) { try { var a = (CUE4Parse.UE4.VirtualFileSystem.AbstractAesVfsReader)v; Console.WriteLine($"{v.Name} enc={a.IsEncrypted} test={a.TestAesKey(key)}"); a.MountTo(p.Files as CUE4Parse.FileProvider.Vfs.FileProviderDictionary, StringComparer.OrdinalIgnoreCase, key, null); } catch (Exception e) { Console.WriteLine(v.Name + " ERR " + e); } } return; }
var usmap = Path.Combine(ext, "marvel_rivals.usmap");
if (File.Exists(usmap)) p.MappingsContainer = new CUE4Parse.MappingsProvider.Usmap.FileUsmapTypeMappingsProvider(usmap, StringComparer.OrdinalIgnoreCase);
p.PostMount();
Console.Error.WriteLine($"files {p.Files.Count}");

var mode = args[0];
if (mode == "list") {
    foreach (var f in p.Files.Keys.Where(k => args.Skip(1).All(a => k.Contains(a, StringComparison.OrdinalIgnoreCase))).OrderBy(k => k)) Console.WriteLine(f);
} else if (mode == "raw") {
    var outDir = args[2];
    foreach (var (k, f) in p.Files.Where(kv => kv.Key.Contains(args[1], StringComparison.OrdinalIgnoreCase))) {
        var dst = Path.Combine(outDir, k.Replace('/', Path.DirectorySeparatorChar));
        Directory.CreateDirectory(Path.GetDirectoryName(dst));
        File.WriteAllBytes(dst, f.Read());
        Console.WriteLine(dst);
    }
} else if (mode == "json") {   // 패키지 내보내기 전부를 JSON 으로 (어떤 재질·텍스처를 쓰는지 볼 때)
    Console.WriteLine(Newtonsoft.Json.JsonConvert.SerializeObject(p.LoadPackage(args[1]).GetExports(), Newtonsoft.Json.Formatting.Indented));
} else Export.Run(p, mode, args[1], args[2]);
