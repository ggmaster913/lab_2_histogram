# Основа из ЛР 1

В папку включены заголовки из рабочей копии ЛР 1 третьего семестра. Они позволяют собирать ЛР 2 отдельно. Дерево взято из локальной версии с правками автора ЛР 1. [Исходный проект дерева](https://github.com/Talagirabe/sem3_laba_1/tree/1b41de72f23666e7fef7bab86de42d81f6428109). [Источник коллекций, указанный в ЛР 1](https://github.com/Pavel-V418/Laba1_Sem_3/tree/3193605247bc8227b23220a6289c986479b93277/include/LR2).

- `include/tree/BinarySearchTree.h` содержит `AVLTree`, узлы, поиск, вставку, удаление, повороты и проверку инвариантов.
- `include/tree/Traversal.h` содержит стек и курсор обхода. `Format.h` и `Serialization.tpp` нужны для подключения заголовка дерева.
- `include/LR2/sequence.h` задаёт интерфейс последовательности. `mutableArraySequence.h`, `arraySequence.h` и `dynamicArray.h` реализуют её на динамическом массиве.
- `include/LR2/i_collection.h`, `i_enumerable.h` и `i_enumerator.h` задают интерфейсы коллекции и обхода. `option.h` описывает необязательное значение.

Имя каталога `LR2` унаследовано от ЛР 1. В ЛР 2 вся работа с деревом сосредоточена в `include/avl_dictionary.h` основного проекта.
