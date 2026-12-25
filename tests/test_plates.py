import pytest

from plate_samples import plates


@pytest.mark.parametrize("raw,clean", [("51C-123.45", "51C12345"), (" 51c 123 45 ", "51C12345"), ("", ""), (None, "")])
def test_normalise(raw, clean):
    assert plates.normalise(raw) == clean


@pytest.mark.parametrize("text,ok", [
    ("51C12345", True), ("51C1234", True), ("50LD05701", True), ("61RM01234", True), ("82B167176", True),
    ("51C123", False), ("C1234567", False), ("51123456", False), ("", False)])
def test_valid(text, ok):
    assert plates.is_valid(text) == ok


@pytest.mark.parametrize("read,fixed", [
    ("3OF25658", "30F25658"), ("51C1Z34S", "51C12345"), ("51812345", "51B12345"), ("51C12345", "51C12345"),
    ("50LD057O1", "50LD05701"), ("__499", "499"), ("KP4999", "KP4999")])
def test_letters_and_digits_mixed_up_are_put_right(read, fixed):
    assert plates.fix(read) == fixed


@pytest.mark.parametrize("text,shown", [("51C12345", "51C-123.45"), ("51C1234", "51C-1234"),
                                        ("50LD05701", "50LD-057.01"), ("KP4999", "KP4999")])
def test_pretty(text, shown):
    assert plates.pretty(text) == shown


def test_vote_takes_the_plate_most_pictures_agree_on():
    assert plates.vote([("51C12345", .8), ("51C12345", .7), ("51C12346", .95)])[0] == "51C12345"


def test_vote_prefers_a_possible_plate():
    assert plates.vote([("51C1", .99), ("51C12345", .6)])[0] == "51C12345"


def test_vote_of_nothing():
    assert plates.vote([]) == ("", 0.0)
    assert plates.vote([("", 0.0)]) == ("", 0.0)


def test_vote_is_less_sure_when_the_pictures_disagree():
    sure = plates.vote([("51C12345", .9)] * 3)[1]
    split = plates.vote([("51C12345", .9), ("51C12345", .9), ("51C12346", .9)])[1]
    assert sure == pytest.approx(.9) and split < .7
