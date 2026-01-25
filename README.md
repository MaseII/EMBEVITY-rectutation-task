# EMBEVITY-rectutation-task
Zadanie rekrutacyjne do firmy EMBEVITY z dnia 15.01.2026. Zadanie polega na stworzeniu symulatora czujnika BM1390GLV-ZTR oraz programu wyznaczającego wysokość na której znajduje się symulowany czujnik. 

HOW TO RUN
Progrmay posługują się systemem komunikacj Windows Socket 2.0 więc nie będa one działać w systemach mac oraz linux.
Pliki .exe oraz plik 222.txt powinny znajdowac się w jednym folderze.
kompilowane przy użyciu MinGW bez Cmake
g++ -o app.exe main_app.cpp -lws2_32 
g++ -o simulator.exe simulator.cpp -lws2_32

Programy po kompilacji mogą byc uruchomione w dowolnej kolejności.

Program app.exe może przyjmować 3 wartości wejściowe w kolejności:
1. czułość - szerokość piętra w metrach (domyslnie 0.2m) w wypadku podania wartości mniejszej od 0 zostanie ona zmieniona na wartość dodatnią,
2. stała czasowa - czas, przez który wartość wysokośći musi być podtrzymywana aby program przeskoczył o piętro w milisekundach (domyslnie 100ms minimalnie 0),
3. okres próbkowania - okres pobierania nowych danych w milisekundach (domyslnie 100ms minimalnie 20ms).
