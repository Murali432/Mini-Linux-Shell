/*
  Name        : Muralikrishna Y K
  Date        : 18-12-2025
  Description : minishell project
*/

#include "main.h"

int main()
{
    system("clear");
    char prompt_string[50] = "minishell$: ";
    char input_string[50];

    scan_input(prompt_string, input_string);
    return 0;
}
