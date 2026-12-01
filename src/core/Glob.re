let isPattern = text => String.contains(text, '*');

let matches = (pattern, text) => {
  let patternLength = String.length(pattern);
  let textLength = String.length(text);
  let rec from = (index, position) =>
    if (index == patternLength) {
      position == textLength;
    } else if (pattern.[index] == '*') {
      from(index + 1, position)
      || position < textLength
      && from(index, position + 1);
    } else {
      position < textLength
      && pattern.[index] == text.[position]
      && from(index + 1, position + 1);
    };
  from(0, 0);
};

let matchesAny = (patterns, text) =>
  List.exists(pattern => matches(pattern, text), patterns);
