/*
 * test1.cpp
 *
 

#include <iostream>
#include <fstream>
#include <string>
#include <cctype>

using namespace std;
int main()
{
    ifstream in("D:\\cpp\\ChunkReader\\data\\sample.txt");
    if (!in)
    {
        cout << "File could not be opened" << endl;
        return 1;
    }
    cout << "File opened successfully" << endl;

    string line;
    int lines = 0;
    size_t chars = 0;
    int shown = 0;
    int words = 0;


    while (getline(in, line))
    {
        ++lines;
        chars += line.size();

        if (shown < 3) {
            cout << "line " << lines << ": " << line << endl;
            ++shown;
        }

        bool inWord = false;
        for (char c : line)
        {
            if (isspace(static_cast<unsigned char>(c)))
            {
                if (inWord)
                {
                    ++words;
                    inWord = false;
                }
            }
            else
            {
                inWord = true;
            }
        }
        if (inWord) { ++words; inWord = false; }
    }

    cout << "Total lines: " << lines << endl;
    cout << "Total characters: " << chars << endl;
    cout << "Total words: " << words << endl;


    in.close();
    return 0;
}

*/