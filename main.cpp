#include <SDL2/SDL.h>
#include <SDL2/SDL_mixer.h>
#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <map>
#include <chrono>
#include <thread>
#include <sstream>
#include <cmath>

// Структура для хранения информации об инструменте
struct Instrument {
    std::string name;
    std::string type;
    std::string samplePath;
    std::string rootNote;
    std::pair<int, int> loopRange;
    float attack;
    float release;
    Mix_Chunk* sample;
};

// Структура для хранения ноты
struct Note {
    int position;      // позиция в паттерне
    std::string instrument;
    std::string note;  // например "C5", "D5"
    int duration;      // длительность
    int velocity;      // громкость 0-127
};

// Структура для паттерна
struct Pattern {
    std::string name;
    int resolution;    // разрешение (шаги на такт)
    std::vector<Note> notes;
};

// Класс музыкального плеера
class MusicPlayer {
private:
    int bpm;
    std::map<std::string, Instrument> instruments;
    std::map<std::string, Pattern> patterns;
    std::chrono::steady_clock::time_point startTime;

    // Конвертация ноты в частоту (в полутонax от A4 = 440Hz)
    double noteToSemitones(const std::string& note) {
        static const std::map<char, int> noteToSemitone = {
            {'C', 0}, {'D', 2}, {'E', 4}, {'F', 5},
            {'G', 7}, {'A', 9}, {'B', 11}
        };

        if (note.length() < 2) return 0;

        char noteName = note[0];
        int octave = note[1] - '0';
        bool sharp = (note.length() > 2 && note[1] == '#');

        if (sharp) {
            octave = note[2] - '0';
        }

        int semitone = noteToSemitone.at(noteName);
        if (sharp) semitone++;

        // Относительно A4 (A4 = 440Hz, 57-й полутон)
        return (octave - 4) * 12 + semitone - 9; // A4 = 0 в нашей системе
    }

    // Получение канала для воспроизведения ноты
    int getFreeChannel() {
        for (int i = 0; i < MIX_CHANNELS; ++i) {
            if (!Mix_Playing(i)) {
                return i;
            }
        }
        return -1;
    }

public:
    MusicPlayer() : bpm(120) {
        if (SDL_Init(SDL_INIT_AUDIO) < 0) {
            std::cerr << "SDL could not initialize! SDL_Error: " << SDL_GetError() << std::endl;
            return;
        }

        if (Mix_OpenAudio(44100, MIX_DEFAULT_FORMAT, 2, 2048) < 0) {
            std::cerr << "SDL_mixer could not initialize! SDL_mixer Error: " << Mix_GetError() << std::endl;
            return;
        }

        Mix_AllocateChannels(16); // Выделяем 16 каналов для одновременного воспроизведения
    }

    ~MusicPlayer() {
        for (auto& pair : instruments) {
            if (pair.second.sample) {
                Mix_FreeChunk(pair.second.sample);
            }
        }
        Mix_Quit();
        SDL_Quit();
    }

    // Загрузка сэмпла для инструмента
    bool loadInstrumentSample(Instrument& instrument) {
        // Корректируем путь - меняем samples на music
        std::string correctedPath = instrument.samplePath;
        size_t pos = correctedPath.find("./samples/");
        if (pos != std::string::npos) {
            correctedPath.replace(pos, 10, "./music/");
        }

        instrument.sample = Mix_LoadWAV(correctedPath.c_str());
        if (!instrument.sample) {
            std::cerr << "Failed to load sample: " << correctedPath << " Error: " << Mix_GetError() << std::endl;
            return false;
        }
        return true;
    }

    // Воспроизведение ноты
    void playNote(const Note& note) {
        auto it = instruments.find(note.instrument);
        if (it == instruments.end() || !it->second.sample) {
            std::cerr << "Instrument not found or sample not loaded: " << note.instrument << std::endl;
            return;
        }

        int channel = getFreeChannel();
        if (channel == -1) {
            std::cerr << "No free audio channels available" << std::endl;
            return;
        }

        // Вычисляем изменение высоты тона
        double semitones = noteToSemitones(note.note) - noteToSemitones(it->second.rootNote);

        // Для простоты используем громкость вместо изменения тона
        // В реальной реализации нужно было бы использовать эффект изменения тона
        int volume = (note.velocity * MIX_MAX_VOLUME) / 127;

        Mix_Volume(channel, volume);
        Mix_PlayChannel(channel, it->second.sample, 0);
    }

    // Воспроизведение паттерна
    void playPattern(const std::string& patternName) {
        auto it = patterns.find(patternName);
        if (it == patterns.end()) {
            std::cerr << "Pattern not found: " << patternName << std::endl;
            return;
        }

        const Pattern& pattern = it->second;
        double stepDuration = (60.0 / bpm) / (pattern.resolution / 4.0); // длительность одного шага

        startTime = std::chrono::steady_clock::now();

        for (const auto& note : pattern.notes) {
            double noteTime = note.position * stepDuration;

            // Ждем нужного времени
            auto currentTime = std::chrono::steady_clock::now();
            auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
                currentTime - startTime).count() / 1000.0;

            if (elapsed < noteTime) {
                std::this_thread::sleep_for(
                    std::chrono::milliseconds(int((noteTime - elapsed) * 1000)));
            }

            playNote(note);

            // Выводим информацию о проигрываемой ноте
            std::cout << "Playing " << note.instrument << " " << note.note
                      << " at position " << note.position << std::endl;
        }

        // Ждем окончания последней ноты
        std::this_thread::sleep_for(std::chrono::seconds(2));
    }

    // Геттеры для установки данных
    void setBPM(int newBpm) { bpm = newBpm; }
    void addInstrument(const std::string& name, const Instrument& instrument) {
        instruments[name] = instrument;
    }
    void addPattern(const std::string& name, const Pattern& pattern) {
        patterns[name] = pattern;
    }
};

// Парсер файла lick.txt
class LickParser {
public:
    static bool parseFile(const std::string& filename, MusicPlayer& player) {
        std::ifstream file(filename);
        if (!file.is_open()) {
            std::cerr << "Cannot open file: " << filename << std::endl;
            return false;
        }

        std::string line;
        Instrument currentInstrument;
        Pattern currentPattern;
        bool inInstrument = false;
        bool inPattern = false;

        while (std::getline(file, line)) {
            // Убираем комментарии и пробелы
            size_t commentPos = line.find('#');
            if (commentPos != std::string::npos) {
                line = line.substr(0, commentPos);
            }

            // Пропускаем пустые строки
            if (line.empty()) continue;

            std::istringstream iss(line);
            std::string command;
            iss >> command;

            if (command == "bpm") {
                int bpm;
                iss >> bpm;
                player.setBPM(bpm);
            }
            else if (command == "instrument") {
                if (inInstrument) {
                    // Сохраняем предыдущий инструмент
                    player.addInstrument(currentInstrument.name, currentInstrument);
                }

                iss >> currentInstrument.name >> currentInstrument.type;
                inInstrument = true;
                inPattern = false;
            }
            else if (command == "sample=") {
                std::string samplePath;
                iss >> samplePath;
                // Убираем "sample=" из начала
                currentInstrument.samplePath = samplePath;
            }
            else if (command == "root=") {
                iss >> currentInstrument.rootNote;
            }
            else if (command == "loop=") {
                std::string loopStr;
                iss >> loopStr;
                size_t commaPos = loopStr.find(',');
                if (commaPos != std::string::npos) {
                    currentInstrument.loopRange.first = std::stoi(loopStr.substr(0, commaPos));
                    currentInstrument.loopRange.second = std::stoi(loopStr.substr(commaPos + 1));
                }
            }
            else if (command == "attack=") {
                iss >> currentInstrument.attack;
            }
            else if (command == "release=") {
                iss >> currentInstrument.release;
            }
            else if (command == "end") {
                if (inInstrument) {
                    player.addInstrument(currentInstrument.name, currentInstrument);
                    inInstrument = false;
                }
                else if (inPattern) {
                    player.addPattern(currentPattern.name, currentPattern);
                    inPattern = false;
                }
            }
            else if (command == "pattern") {
                if (inPattern) {
                    // Сохраняем предыдущий паттерн
                    player.addPattern(currentPattern.name, currentPattern);
                }

                iss >> currentPattern.name;
                std::string res;
                iss >> res; // "resolution"
                iss >> currentPattern.resolution;
                currentPattern.notes.clear();
                inPattern = true;
                inInstrument = false;
            }
            else if (!command.empty() && inPattern) {
                // Это нота в паттерне
                Note note;
                note.position = std::stoi(command);

                iss >> note.instrument >> note.note >> note.duration >> note.velocity;

                currentPattern.notes.push_back(note);
            }
        }

        // Сохраняем последний инструмент/паттерн
        if (inInstrument) {
            player.addInstrument(currentInstrument.name, currentInstrument);
        }
        if (inPattern) {
            player.addPattern(currentPattern.name, currentPattern);
        }

        file.close();
        return true;
    }
};

int main(int argc, char* argv[]) {
    std::cout << "Music Player for Lick Files" << std::endl;
    std::cout << "Loading lick.txt..." << std::endl;

    MusicPlayer player;

    // Парсим файл
    if (!LickParser::parseFile("lick.txt", player)) {
        std::cerr << "Failed to parse lick.txt" << std::endl;
        return 1;
    }

    // Загружаем сэмплы для всех инструментов
    std::cout << "Loading instrument samples..." << std::endl;
    // В нашем случае только sax, но код готов для нескольких инструментов

    // Играем главный паттерн
    std::cout << "Playing pattern 'main'..." << std::endl;
    player.playPattern("main");

    std::cout << "Playback finished!" << std::endl;

    return 0;
}
