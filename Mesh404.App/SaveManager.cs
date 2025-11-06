using System;
using System.Collections.Generic;
using System.IO;
using System.Text.Json;

namespace Mesh404.App
{
    public class SaveState
    {
        public bool MazeCompleted { get; set; }
        public bool TerminalSolved { get; set; }
        public bool ShardsCollected { get; set; }
    }

    public static class SaveManager
    {
        public static string SavePath = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "Mesh404", "save.json");

        public static SaveState Load()
        {
            try
            {
                if (File.Exists(SavePath))
                {
                    var json = File.ReadAllText(SavePath);
                    return JsonSerializer.Deserialize<SaveState>(json) ?? new SaveState();
                }
            }
            catch {}
            return new SaveState();
        }

        public static void Save(SaveState state)
        {
            try
            {
                Directory.CreateDirectory(Path.GetDirectoryName(SavePath)!);
                var json = JsonSerializer.Serialize(state, new JsonSerializerOptions{ WriteIndented = true });
                File.WriteAllText(SavePath, json);
            }
            catch {}
        }
    }
}
