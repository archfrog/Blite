using System.Collections.Generic;
using System.Text;

namespace BriefLite.Characters
{
    /// <summary>
    /// Text is stored as arrays of Unicode code points (one int per character).
    /// These helpers convert between code points and .NET strings.
    /// </summary>
    public static class CodePoints
    {
        public static readonly int[] Empty = new int[0];

        public static string ToText(int codePoint)
        {
            if (Rune.IsValid(codePoint))
            {
                return char.ConvertFromUtf32(codePoint);
            }
            return "�";
        }

        public static string ToText(int[] codePoints)
        {
            return ToText(codePoints, 0, codePoints.Length);
        }

        public static string ToText(int[] codePoints, int start, int end)
        {
            var text = new StringBuilder(end - start);
            for (int i = start; i < end; i++)
            {
                int c = codePoints[i];
                if (c < 0x10000 && !char.IsSurrogate((char)c))
                {
                    text.Append((char)c);
                }
                else
                {
                    text.Append(ToText(c));
                }
            }
            return text.ToString();
        }

        public static int[] FromText(string text)
        {
            var codePoints = new List<int>(text.Length);
            foreach (Rune rune in text.EnumerateRunes())
            {
                codePoints.Add(rune.Value);
            }
            return codePoints.ToArray();
        }

        /// <summary>
        /// For each UTF-16 index of <paramref name="text"/>, the index of the code
        /// point it belongs to. The array has one extra entry for the end.
        /// </summary>
        public static int[] Utf16IndexMap(string text)
        {
            var map = new int[text.Length + 1];
            int index = 0;
            for (int i = 0; i < text.Length; i++)
            {
                map[i] = index;
                if (char.IsHighSurrogate(text[i]) && i + 1 < text.Length && char.IsLowSurrogate(text[i + 1]))
                {
                    map[i + 1] = index;
                    i++;
                }
                index++;
            }
            map[text.Length] = index;
            return map;
        }

        /// <summary>Number of UTF-16 units needed for the code point.</summary>
        public static int Utf16Length(int codePoint)
        {
            if (codePoint >= 0x10000)
            {
                return 2;
            }
            return 1;
        }

        public static int[] Concat(int[] first, int[] second)
        {
            var result = new int[first.Length + second.Length];
            first.CopyTo(result, 0);
            second.CopyTo(result, first.Length);
            return result;
        }

        public static int[] Concat(int[] first, int[] second, int[] third)
        {
            var result = new int[first.Length + second.Length + third.Length];
            first.CopyTo(result, 0);
            second.CopyTo(result, first.Length);
            third.CopyTo(result, first.Length + second.Length);
            return result;
        }

        public static int[] Repeat(int codePoint, int count)
        {
            var result = new int[count];
            for (int i = 0; i < count; i++)
            {
                result[i] = codePoint;
            }
            return result;
        }

        public static int[] Spaces(int count)
        {
            return Repeat(' ', count);
        }

        public static int[] Single(int codePoint)
        {
            return new int[] { codePoint };
        }
    }
}
