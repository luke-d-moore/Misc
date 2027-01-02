alias selfplay='g++ -ffast-math -fopenmp -std=c++17 -O3 -march=native trainChess.cpp -o trainchess && ./trainchess'
alias buildtrain='g++ -ffast-math -fopenmp -std=c++17 -O3 -march=native trainChess.cpp -o trainchess'
alias buildchess='g++ -ffast-math -fopenmp -std=c++17 -O3 -march=native playChess.cpp -o playchess'
alias testchess='buildchess && g++ -O3 -march=native -std=c++17 -ffast-math -fopenmp chess_tests.cpp -o chess_tests && ./chess_tests && ./playchess --test'

alias playchess='buildchess && ./playchess'

alias trainchess='rm -f chess_weights.bin && clear && g++ -ffast-math -fopenmp -std=c++17 -O3 -march=native trainChess.cpp -o trainchess && ./trainchess'

alias tournament='g++ -O3 -march=native -fopenmp -std=c++17 tournament.cpp -o tournament'
alias runtournament='g++ -O3 -march=native -fopenmp -std=c++17 tournament.cpp -o tournament && ./tournament --depth=14'
alias analyze='g++ -fopenmp -std=c++17 -O3 -march=native chess_analyzer.cpp -o chess_analyzer && ./chess_analyzer'