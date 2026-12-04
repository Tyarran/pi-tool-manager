class Text {
  constructor(text) {
    this.text = text;
  }

  setText(text) {
    this.text = text;
  }

  render() {
    return this.text.split("\n");
  }
}

module.exports = { Text };
