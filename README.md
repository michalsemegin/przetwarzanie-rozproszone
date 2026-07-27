# Projekt

# TEMAT - Dowozy z supermarketu

W pewnej ultrabiednej wsi (Dubaice Świętokrzyskie) mieszkańcy zamawiają co pewien czas towary z supermarketu. Każdy mieszkaniec zamawia maksymalnie
X jednostek towaru i wybiera jeden z B busów, który ma przewieźć towar z miasta na wieś. Busy to zasoby niezależne (a więc każdy bus to osobna sekcja
krytyczna). Każdy bus ma identyczną maksymalną pojemność P. Bus nie rusza, dopóki nie zapełni się tak, że już nie da rady dołożyć kolejnego zamówienia.
Busy to zasób, nie proces!! Busy są spółdzielcze, więc jeden z mieszkańców może być tymczasowo wyznaczony na kierowcę - Kierowca nie zarządza zapełnieniem
busa - jest wyznaczony wtedy gdy już wiadomo, że bus jest zapełniony. Wyznaczenie powinno nastąpić na podstawie jakiejś deterministycznej reguły spośród
tych mieszkańców, którzy wybrali ten bus.
Po zapełnieniu bus jedzie do miasta po towar, mieszkańcy czekają na powrót. Wyznaczony kierowca powiadamia pozostałych, kiedy wrócił z towarem.
Wersja uproszczona: Jest jeden bus, każdy mieszkaniec zamawia tyle samo towaru. Kierowcy mogą być osobnymi procesami po jednym dla każdego busa
