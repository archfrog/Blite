using System;
using System.Collections.Generic;

namespace Demo
{
    /// <summary>A small sample to check C# colouring.</summary>
    [Serializable]
    public sealed class Program
    {
        private const int Max = 0x7F;   // hex constant
        private static readonly string Url = "https://example.com/a//b"; // not a comment inside
        private static string path = @"C:\temp\";

        public static async Task<int> Main(string[] args)
        {
            #region Setup
            var list = new List<double> { 1.5, 2e10, 3.0m };
            char c = '\n';
            /* block comment
               spanning lines with "quotes" */
            string name = $"Hello {args.Length} \"world\"";
            string raw = """
                Raw string literal
                """;
            if (list.Count > 0 && c != 'x') // TODO: remove
            {
                foreach (var item in list) Console.WriteLine(item);
            }
            #endregion
            return await Task.FromResult(0);
        }
    }
}
