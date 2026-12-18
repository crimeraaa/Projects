import re

words: list[str] = []
with open("./html_word_list.txt", 'r') as file:
    for line in file:
        found: list[str] = re.findall(r'<span class="wl-word">([A-Z]{4})</span>', line)
        if (len(found) > 0):
            print(found)
            words += found


with open("./word_list.txt", 'w') as file:
    for word in words:
        file.write(word)
        file.write('\n')
