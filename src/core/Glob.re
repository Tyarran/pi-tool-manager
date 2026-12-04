let isPattern = text => String.contains(text, '*');

let matches = (pattern, text) => {
  let patternLength = String.length(pattern);
  let textLength = String.length(text);
  let rec onlyStars = index =>
    index == patternLength || pattern.[index] == '*' && onlyStars(index + 1);
  let rec from = (index, position, lastStar) =>
    if (position == textLength) {
      onlyStars(index);
    } else if (index < patternLength && pattern.[index] == '*') {
      from(index + 1, position, Some((index + 1, position)));
    } else if (index < patternLength && pattern.[index] == text.[position]) {
      from(index + 1, position + 1, lastStar);
    } else {
      switch (lastStar) {
      | Some((resume, start)) =>
        from(resume, start + 1, Some((resume, start + 1)))
      | None => false
      };
    };
  from(0, 0, None);
};

let matchesAny = (patterns, text) =>
  List.exists(pattern => matches(pattern, text), patterns);
